/*  Heuristic Optimization assignment, 2015.
    Adapted by Jérémie Dubois-Lacoste from the ILSLOP implementation
    of Tommaso Schiavinotto:
    ---
    ILSLOP Iterated Lcaol Search Algorithm for Linear Ordering Problem
    Copyright (C) 2004  Tommaso Schiavinotto (tommaso.schiavinotto@gmail.com)

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <assert.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "optimization.h"
#include "utilities.h"

t_lop lop_create(t_mat_cell *const cost_mat_2d, const size_t size) {
  int *const diff_mat_2d = malloc(size * size * sizeof(*diff_mat_2d));
  if (!diff_mat_2d) {
    fatal("lop_create: out of memory.");
  }
  for (size_t a = 0; a < size; a++) {
    long int sum = 0;
    for (size_t b = 0; b < size; b++) {
      diff_mat_2d[size * a + b] =
          (int)cost_mat_2d[size * b + a] - (int)cost_mat_2d[size * a + b];
      sum += labs((long int)diff_mat_2d[size * a + b]);
    }
    // The insert neighborhood adds the differences of a row in an int.
    if (sum > INT_MAX) {
      fatal("lop_create: the costs of the instance are too high.");
    }
  }
  return (t_lop){
      .cost_mat_2d = cost_mat_2d, .diff_mat_2d = diff_mat_2d, .size = size};
}

void lop_free(t_lop *const lop) {
  free(lop->cost_mat_2d);
  free(lop->diff_mat_2d);
  *lop = (t_lop){0};
}

t_cost computeCost(const t_lop *const lop, const size_t *const sol_1d) {
  const t_mat_cell *const cost_mat_2d = lop->cost_mat_2d;
  const size_t size = lop->size;

  t_cost sum = 0;
  /* Diagonal value are not considered */
  for (size_t h = 0; h < size; h++)
    for (size_t k = h + 1; k < size; k++) {
      sum += cost_mat_2d[size * sol_1d[h] + sol_1d[k]];
    }
  return sum;
}

long int get_cost_diff_with_shuffle(const t_lop *const lop,
                                    const size_t *const sol,
                                    const size_t *const neighb_delta) {
  const t_mat_cell *const cost_mat_2d = lop->cost_mat_2d;
  const size_t size = lop->size;
  DPRINTF("executing... \n");

  long int cost_diff = 0;

  for (size_t moved_idx = 0; moved_idx < size; moved_idx++) {
    const size_t moved_pos = neighb_delta[moved_idx];
    if (moved_pos == moved_idx) {
      continue;
    }

    const size_t moved_sol = sol[moved_idx];
    const size_t moved_row = size * moved_sol;

    /* Pairs (moved_idx, right_idx) with moved_idx < right_idx */
    for (size_t right_idx = moved_idx + 1; right_idx < size; right_idx++) {
      if (moved_pos <= neighb_delta[right_idx]) {
        continue;
      }
      const size_t right_sol = sol[right_idx];
      const size_t right_row_offset = (size_t)size * right_sol;
      cost_diff += (long int)cost_mat_2d[right_row_offset + moved_sol] -
                   (long int)cost_mat_2d[moved_row + right_sol];
    }

    /*
     * Pairs (left_idx, moved_idx) with left_idx < moved_idx.
     */
    for (size_t left_idx = 0; left_idx < moved_idx; left_idx++) {
      if (neighb_delta[left_idx] != left_idx || left_idx <= moved_pos) {
        continue;
      }
      const size_t left_value = sol[left_idx];
      const size_t left_row_offset = (size_t)size * left_value;
      cost_diff += (long int)cost_mat_2d[moved_row + left_value] -
                   (long int)cost_mat_2d[left_row_offset + moved_sol];
    }
  }

// this is a test of the good result runing only when NDEBUG is defined. It is
// slowing considerably the execution. as multiple ComputeCost are made.
#ifndef NDEBUG
  size_t *new_sol_ndebug = malloc(size * sizeof(size_t));
  assert(new_sol_ndebug);
  array_apply_shuffle(new_sol_ndebug, neighb_delta, sol, size);
  t_cost cost_assert = computeCost(lop, sol);
  t_cost new_cost_assert = computeCost(lop, new_sol_ndebug);
  assert(cost_assert + cost_diff == new_cost_assert);
  free(new_sol_ndebug);
  DPRINTF("cost_diff computed : %ld\n", cost_diff);
#endif

  return cost_diff;
}

t_delta_cost cost_if_swap_delta(const t_lop *const lop,
                                const size_t *const sol_1d, const size_t i,
                                const size_t j) {
  const t_mat_cell *const cost_mat_2d = lop->cost_mat_2d;
  const size_t size = lop->size;

  assert(cost_mat_2d);
  assert(sol_1d);
  assert(i < size);
  assert(j < size);
  assert(get_max_array(sol_1d, size) < size);

  if (i == j || size < 2) {
    return 0;
  }

  const size_t left = min(i, j);
  const size_t right = max(i, j);

  const size_t left_sol = sol_1d[left];
  const size_t right_sol = sol_1d[right];
  const size_t left_row_offset = size * left_sol;
  const size_t right_row_offset = size * right_sol;

  t_delta_cost delta = (long int)cost_mat_2d[right_row_offset + left_sol] -
                       (long int)cost_mat_2d[left_row_offset + right_sol];

  for (size_t k = left + 1; k < right; k++) {
    const size_t middle_value = sol_1d[k];
    const size_t middle_row_offset = size * middle_value;

    delta += cost_mat_2d[right_row_offset + middle_value];
    delta -= cost_mat_2d[left_row_offset + middle_value];
    delta += cost_mat_2d[middle_row_offset + left_sol];
    delta -= cost_mat_2d[middle_row_offset + right_sol];
  }

  return delta;
}

t_delta_cost rand_swaps_with_delta(const t_lop *const lop, size_t *const sol_1d,
                                   const float rate) {
  assert(rate >= 0); // rate can be greater than 1. But it would be wise to just
                     // generate a new solution.
  assert(sol_1d);
#ifndef NDEBUG
  const t_cost assert_cost_before = computeCost(lop, sol_1d);
#endif

  t_delta_cost delta = 0;
  const size_t n_swaps = (size_t)(rate * lop->size);
  for (size_t n = 0; n < n_swaps; n++) {
    const size_t i = randInt(0, lop->size - 1);
    const size_t j = randInt(0, lop->size - 1);
    delta += cost_if_swap_delta(lop, sol_1d, i, j);
    swap(sol_1d, i, j);
  }

  assert(get_max_array(sol_1d, lop->size) < lop->size);
  assert(delta == (t_delta_cost)computeCost(lop, sol_1d) -
                      (t_delta_cost)assert_cost_before);
  return delta;
}

t_mat_cell *prefix_sum_per_row_2d(const t_mat_cell *const mat, size_t n_rows,
                                  const size_t n_columns) {

  t_mat_cell *sum_row_2d = malloc(n_columns * n_columns * sizeof(t_mat_cell));
  assert(sum_row_2d);
  for (size_t i = 0; i < n_rows; i++) {
    sum_row_2d[n_columns * i] = mat[n_columns * i];
    for (size_t j = 1; j < n_columns; j++) {
      assert(MAX_COST_CELL -
             sum_row_2d[n_columns * i + j - 1 >= mat[n_columns * i + j]]);
      sum_row_2d[n_columns * i + j] =
          sum_row_2d[n_columns * i + j - 1] + mat[n_columns * i + j];
    }
  }

  return sum_row_2d;
}

size_t get_n_transpose(const size_t size) {

  if (size < 2) {
    return 0;
  } else if (size == 2) {
    return 1;
  }
  DPRINTF("get_n_transpose: for a %zu array, there is %zu transpose\n", size,
          (size));
  return size;
}

size_t get_n_inserts(const size_t size) {
  assert(MAX_SIZEMAT - (size - 1) * (size - 1) >= 0);
  size_t n_inserts = (size - 1) * (size - 1);
  if (size < 2) {
    n_inserts = 0;
  } else if (size == 2) {
    n_inserts = 3;
  }

  DPRINTF("for a %zu array, there is %zu insert\n", size, n_inserts);

  return n_inserts;
}

size_t get_n_exchange(const size_t size) {
  if (size < 2) {
    return 0;
  }
  return size * (size - 1) / 2;
}

t_delta_cost cost_delta_exchange(const t_lop *const lop, size_t *const sol_1d,
                                 const bool is_first) {
  const int *const diff_mat_2d = lop->diff_mat_2d;
  const size_t size = lop->size;

  t_delta_cost best_delta = 0;
  size_t best_i = 0;
  size_t best_j = 0;

  // to_i_delta_1d[j]: cost delta of moving the element at j to the position i.
  t_delta_cost *const to_i_delta_1d = malloc(size * sizeof(*to_i_delta_1d));
  assert(to_i_delta_1d);

  for (size_t i = 0; i + 1 < size; i++) {
    const int *const diff_i = &diff_mat_2d[size * sol_1d[i]];
    // cost delta of moving the element at i after all elements in ]i, j[.
    t_delta_cost i_forward_delta = 0;

    for (size_t j = i + 1; j < size; j++) {
      if (i == 0) {
        // Initialized only when needed, so that finding an early improvement
        // with the first pivot rule stays cheap.
        const int *const diff_j = &diff_mat_2d[size * sol_1d[j]];
        t_delta_cost to_front_delta = 0;
        for (size_t k = 0; k < j; k++) {
          to_front_delta -= diff_j[sol_1d[k]];
        }
        to_i_delta_1d[j] = to_front_delta;
      }

      const t_delta_cost cost_delta = to_i_delta_1d[j] + i_forward_delta;
      if (cost_delta > best_delta) {
        best_delta = cost_delta;
        best_i = i;
        best_j = j;
        if (is_first) {
          goto end;
        }
      }

      const int diff_ij = diff_i[sol_1d[j]];
      i_forward_delta += diff_ij;
      // for the next i, j does not have to go over the element at i anymore.
      to_i_delta_1d[j] -= diff_ij;
    }
  }

end:
  free(to_i_delta_1d);
  assert(best_delta == cost_if_swap_delta(lop, sol_1d, best_i, best_j));
  assert(get_max_array(sol_1d, size) < size);

  swap(sol_1d, best_i, best_j);
  return best_delta;
}

t_delta_cost cost_delta_transpose(const t_lop *const lop, size_t *const sol_1d,
                                  const bool is_first) {
  const size_t size = lop->size;
  assert(get_max_array(sol_1d, size) < size);
  t_delta_cost best_delta = 0;
  size_t best_i = 0;
  // best_j necessary as to prevent to a bug with swap if there is no better sol
  // found before the end of the for.
  size_t best_j = 0;

  for (size_t i = 0; i < size; i++) {
    const size_t j = (i + 1) % size;
    const t_delta_cost cost_delta = cost_if_swap_delta(lop, sol_1d, i, j);

    if (cost_delta > best_delta) {
      best_delta = cost_delta;
      best_i = i;
      best_j = j;
      if (is_first) {
        break;
      }
    }
  }
  assert(best_delta == cost_if_swap_delta(lop, sol_1d, best_i, best_j));
  assert(get_max_array(sol_1d, size) < size);

  swap(sol_1d, best_i, best_j);
  return best_delta;
}

/** Move the element at position from to position to, by shifting the elements in
 * between. */
static void apply_insert(size_t *const sol_1d, const size_t from,
                         const size_t to) {
  const size_t moved = sol_1d[from];
  if (from < to) {
    memmove(&sol_1d[from], &sol_1d[from + 1], (to - from) * sizeof(*sol_1d));
  } else {
    memmove(&sol_1d[to + 1], &sol_1d[to], (from - to) * sizeof(*sol_1d));
  }
  sol_1d[to] = moved;
}

/*
 * An insertion from i to j is an insertion from i to the neighbor of j, followed
 * by one transpose. Each candidate of the functions below therefore only costs
 * one addition. The sums fit in an int, see lop_create.
 */

/**
 * Find the best insertion of the element at position from. If its cost delta is
 * higher than min_delta, return it and store the new position in to. Otherwise,
 * return min_delta and do not modify to.
 */
static int best_insert_of(const t_lop *const lop, const size_t *const sol_1d,
                          const size_t from, const int min_delta,
                          size_t *const to) {
  const int *const diff_from = &lop->diff_mat_2d[lop->size * sol_1d[from]];

  // Only the highest delta is computed first. Without the position to remember,
  // there is no branch in the loops.
  int best_delta = min_delta;
  int delta = 0;
  for (size_t j = from; j-- > 0;) {
    delta -= diff_from[sol_1d[j]];
    best_delta = delta > best_delta ? delta : best_delta;
  }
  const int best_front_delta = best_delta;
  delta = 0;
  for (size_t j = from + 1; j < lop->size; j++) {
    delta += diff_from[sol_1d[j]];
    best_delta = delta > best_delta ? delta : best_delta;
  }
  if (best_delta == min_delta) {
    return min_delta;
  }

  // An improvement is rare: go through the elements again to find its position.
  delta = 0;
  size_t j = from;
  if (best_delta == best_front_delta) {
    do {
      delta -= diff_from[sol_1d[--j]];
    } while (delta != best_delta);
  } else {
    do {
      delta += diff_from[sol_1d[++j]];
    } while (delta != best_delta);
  }
  *to = j;
  return best_delta;
}

/**
 * Find the first improving insertion of the element at position from. Return its
 * cost delta and store the new position in to, or return 0 if there is none.
 */
static int first_insert_of(const t_lop *const lop, const size_t *const sol_1d,
                           const size_t from, size_t *const to) {
  const int *const diff_from = &lop->diff_mat_2d[lop->size * sol_1d[from]];

  int delta = 0;
  for (size_t j = from; j-- > 0;) {
    delta -= diff_from[sol_1d[j]];
    if (delta > 0) {
      *to = j;
      return delta;
    }
  }
  delta = 0;
  for (size_t j = from + 1; j < lop->size; j++) {
    delta += diff_from[sol_1d[j]];
    if (delta > 0) {
      *to = j;
      return delta;
    }
  }
  return 0;
}

t_delta_cost cost_delta_insert(const t_lop *const lop, size_t *const sol_1d,
                               const bool is_first) {
#ifndef NDEBUG
  const t_cost assert_cost_before = computeCost(lop, sol_1d);
#endif

  int best_delta = 0;
  size_t best_from = 0;
  size_t best_to = 0;

  for (size_t i = 0; i < lop->size; i++) {
    const int delta = is_first
                          ? first_insert_of(lop, sol_1d, i, &best_to)
                          : best_insert_of(lop, sol_1d, i, best_delta, &best_to);
    if (delta > best_delta) {
      best_delta = delta;
      best_from = i;
      if (is_first) {
        break;
      }
    }
  }

  if (best_delta > 0) {
    apply_insert(sol_1d, best_from, best_to);
  }

  assert(best_delta == (t_delta_cost)computeCost(lop, sol_1d) -
                           (t_delta_cost)assert_cost_before);
  return best_delta;
}

/**
 * Iterative improvement with the insert neighborhood and the CONTINUE pivot
 * rule. After an improvement, the search does not go back to the first element:
 * those already checked can rarely be improved again. It stops when all the
 * elements were checked in a row without improvement, so the result is a local
 * optimum of the insert neighborhood.
 */
static t_delta_cost insert_continue(const t_lop *const lop,
                                    size_t *const sol_1d) {
  t_delta_cost total_delta = 0;
  size_t n_without_improvement = 0;
  size_t from = 0;

  while (n_without_improvement < lop->size) {
    size_t to = from;
    const int delta = best_insert_of(lop, sol_1d, from, 0, &to);
    if (delta > 0) {
      apply_insert(sol_1d, from, to);
      total_delta += delta;
      n_without_improvement = 0;
    } else {
      n_without_improvement++;
    }
    from = from + 1 < lop->size ? from + 1 : 0;
  }
  return total_delta;
}

size_t *sol_start_random(const t_lop *const lop) {
  DPRINTF("executing sol_start_random\n");

  return generate_rand_no_rep_array(lop->size);
}

size_t *sol_start_cw(const t_lop *const lop) {
  const t_mat_cell *const cost_mat_2d = lop->cost_mat_2d;
  const size_t size = lop->size;
  DPRINTF("executing sol_start_c_and_w\n");

  t_mat_cell *sum_row_2d = prefix_sum_per_row_2d(cost_mat_2d, size, size);

#ifndef NDEBUG
  if (size <= 50) {
    DPRINTF("cost matrix:\n");
    print_array_2d(cost_mat_2d, size, size);
    DPRINTF("Prefix sum of matrix:\n");
    print_array_2d(sum_row_2d, size, size);
  }
#endif

  size_t *new_best_start_1d = generate_rand_no_rep_array(size);

  for (size_t i = 0; i < size; i++) {
    size_t best_pos = i;
    t_mat_cell best = 0;
    for (size_t j = i; j < size; j++) {
      size_t sum_row_idx = new_best_start_1d[j];

      // current = cost_mat_2d[i][last] - cost_mat_2d[i][i]
      t_mat_cell last_sum = sum_row_2d[size * sum_row_idx + size - 1];
      t_mat_cell i_sum = sum_row_2d[size * sum_row_idx + i];

      t_mat_cell current = last_sum - i_sum;

      if (current > best) {
        best_pos = j;
        best = current;
      }
    }
    // DPRINTF("best at %u : %u for value %u\n", i, best_pos, best);

    swap(new_best_start_1d, i, best_pos);
  }

  DPRINTF("C_and_W solution\n");
  PARRAY((long int *)new_best_start_1d, size);

  free(sum_row_2d);
  return new_best_start_1d;
}

t_delta_cost lop_iter_impr(const t_lop *const lop, size_t *const sol_1d,
                           const enum pivot_enum pivot_rule,
                           const t_fptr_neighb fptr_neighb) {

#ifndef NDEBUG
  const t_cost assert_cost_before = computeCost(lop, sol_1d);
#endif

  // The neighborhood functions modify sol_1d only if there is an improvement.
  t_delta_cost total_delta = 0;
  if (pivot_rule == CONTINUE && fptr_neighb == cost_delta_insert) {
    total_delta = insert_continue(lop, sol_1d);
  } else {
    t_delta_cost delta;
    while ((delta = fptr_neighb(lop, sol_1d, pivot_rule != BEST)) > 0) {
      total_delta += delta;
    }
  }

  assert(total_delta == (t_delta_cost)computeCost(lop, sol_1d) -
                            (t_delta_cost)assert_cost_before);
  return total_delta;
}

t_delta_cost vnd_lop(const t_lop *const lop, size_t *const sol_1d,
                     const t_vnd_params *const params) {

#ifndef NDEBUG
  const t_cost assert_cost_before = computeCost(lop, sol_1d);
#endif

  t_delta_cost total_delta = 0;
  size_t neighb = 0;
  // try all neighborhoods in order and start again if there is an improvement.
  while (neighb < params->n_neighb && !is_interrupt_requested()) {
    const t_delta_cost delta = lop_iter_impr(lop, sol_1d, params->pivot_rule,
                                             params->neighb_1d[neighb]);
    assert(delta >= 0);
    total_delta += delta;

    // The first neighborhood is already at its local optimum, no need to
    // restart from it.
    if (delta > 0 && neighb > 0) {
      neighb = 0;
    } else {
      neighb++;
    }
  }

  assert(total_delta == (t_delta_cost)computeCost(lop, sol_1d) -
                            (t_delta_cost)assert_cost_before);
  return total_delta;
}
