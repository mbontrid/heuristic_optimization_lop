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

#include "arg_parser.h"
#include "optimization.h"
#include "utilities.h"

#ifdef __MINGW32__
#include <float.h>
#define MAX_FLOAT FLT_MAX
#else
#define MAX_FLOAT MAXFLOAT
#endif

extern struct arguments arguments;

t_cost computeCost(const t_mat_cell *restrict const cost_mat_2d,
                   const size_t *const lo, const size_t size) {
  // #ifndef NDEBUG
  //   DPRINTF("executing computeCost with vector: \n");
  //   print_array_1d(lo, size);
  // #endif

  t_cost sum = 0;
  /* Diagonal value are not considered */
  for (size_t h = 0; h < size; h++)
    for (size_t k = h + 1; k < size; k++) {
      sum += cost_mat_2d[size * lo[h] + lo[k]];
    }
  return sum;
}

long int get_cost_diff_with_shuffle(const t_mat_cell *const cost_mat_2d,
                                    const size_t *const sol,
                                    const size_t *const neighb_delta,
                                    const size_t size) {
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
  t_cost cost_assert = computeCost(cost_mat_2d, sol, size);
  t_cost new_cost_assert = computeCost(cost_mat_2d, new_sol_ndebug, size);
  assert(cost_assert + cost_diff == new_cost_assert);
  free(new_sol_ndebug);
  DPRINTF("cost_diff computed : %ld\n", cost_diff);
#endif

  return cost_diff;
}

t_delta_cost cost_if_swap_delta(const t_mat_cell *restrict const cost_mat_2d,
                                const size_t *restrict const sol_1d,
                                const size_t size, const size_t i,
                                const size_t j) {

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

  // #ifndef NDEBUG
  //   const t_cost sol_cost = computeCost(cost_mat_2d, sol_1d, size);
  //   size_t *const new_sol_assert = malloc(size * sizeof(size_t));
  //   assert(new_sol_assert);
  //   memcpy(new_sol_assert, sol_1d, size * sizeof(size_t));
  //   swap(new_sol_assert, i, j);
  //   const t_cost new_sol_assert_cost =
  //       computeCost(cost_mat_2d, new_sol_assert, size);
  //   assert((long int)sol_cost + delta == (long int)new_sol_assert_cost);
  //   free(new_sol_assert);
  // #endif

  return delta;
}

t_delta_cost rand_swaps_with_delta(const t_cost *restrict const cost_mat,
                                   size_t *restrict const array,
                                   const size_t size, const float rate) {
  assert(rate >= 0); // rate can be greater than 1. But it would be wise to just
                     // generate a new solution.
  assert(array);
#ifndef NDEBUG
  size_t *const assert_old_sol = malloc(size * sizeof(size_t));
  memcpy(assert_old_sol, array, size * sizeof(size_t));
#endif

  t_delta_cost delta = 0;
  const size_t n_mutate = (size_t)(rate * size);
  for (size_t i = 0; i < n_mutate; i++) {
    size_t j = randInt(0, size - 1);
    size_t k = randInt(0, size - 1);
    delta += cost_if_swap_delta(cost_mat, array, size, j, k);
    swap(array, j, k);
  }

  assert(get_max_array(array, size) < size);
#ifndef NDEBUG
  assert(delta ==
         (t_delta_cost)computeCost(cost_mat, array, size) -
             (t_delta_cost)computeCost(cost_mat, assert_old_sol, size));
  free(assert_old_sol);
#endif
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

// diff_mat_2d[size * a + b] = cost[b][a] - cost[a][b]: cost delta when the
// element a goes from directly before b to directly after b.
static int *diff_mat_2d = NULL;

void init_diff_matrix(const t_mat_cell *restrict const cost_mat_2d,
                      const size_t size) {
  free_diff_matrix();
  diff_mat_2d = malloc(size * size * sizeof(*diff_mat_2d));
  if (!diff_mat_2d) {
    fatal("init_diff_matrix: out of memory.");
  }
  for (size_t a = 0; a < size; a++) {
    for (size_t b = 0; b < size; b++) {
      diff_mat_2d[size * a + b] =
          (int)cost_mat_2d[size * b + a] - (int)cost_mat_2d[size * a + b];
    }
  }
}

void free_diff_matrix(void) {
  free(diff_mat_2d);
  diff_mat_2d = NULL;
}

t_delta_cost cost_delta_exchange(const t_mat_cell *restrict const cost_mat_2d,
                                 size_t *const sol_1d, const size_t size,
                                 const bool is_first) {
  assert(diff_mat_2d);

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
  assert(best_delta ==
         cost_if_swap_delta(cost_mat_2d, sol_1d, size, best_i, best_j));
  assert(get_max_array(sol_1d, size) < size);

  swap(sol_1d, best_i, best_j);
  return best_delta;
}

t_delta_cost cost_delta_transpose(const t_mat_cell *restrict const cost_mat_2d,
                                  size_t *const sol_1d, const size_t size,
                                  const bool is_first) {
  assert(get_max_array(sol_1d, size) < size);
  t_delta_cost best_delta = 0;
  size_t best_i = 0;
  // best_j necessary as to prevent to a bug with swap if there is no better sol
  // found before the end of the for.
  size_t best_j = 0;

  for (size_t i = 0; i < size; i++) {
    const size_t j = (i + 1) % size;
    const t_delta_cost cost_delta =
        cost_if_swap_delta(cost_mat_2d, sol_1d, size, i, j);

    if (cost_delta > best_delta) {
      best_delta = cost_delta;
      best_i = i;
      best_j = j;
      if (is_first) {
        break;
      }
    }
  }
  assert(best_delta ==
         cost_if_swap_delta(cost_mat_2d, sol_1d, size, best_i, best_j));
  assert(get_max_array(sol_1d, size) < size);

  swap(sol_1d, best_i, best_j);
  return best_delta;
}

t_delta_cost cost_delta_insert(const t_mat_cell *restrict const cost_mat_2d,
                               size_t *const sol_1d, const size_t size,
                               const bool is_first) {
  assert(diff_mat_2d);

#ifndef NDEBUG
  const t_cost assert_cost_before = computeCost(cost_mat_2d, sol_1d, size);
#endif

  t_delta_cost best_delta = 0;
  size_t best_from = 0;
  size_t best_to = 0;

  /*
   * An insertion from i to j is an insertion from i to the neighbor of j,
   * followed by one transpose. Each candidate therefore only costs one addition.
   */
  for (size_t i = 0; i < size; i++) {
    const int *const diff_i = &diff_mat_2d[size * sol_1d[i]];

    // move the element at i toward the front.
    t_delta_cost cost_delta = 0;
    for (size_t j = i; j-- > 0;) {
      cost_delta -= diff_i[sol_1d[j]];
      if (cost_delta > best_delta) {
        best_delta = cost_delta;
        best_from = i;
        best_to = j;
        if (is_first) {
          goto end;
        }
      }
    }

    // move the element at i toward the back.
    cost_delta = 0;
    for (size_t j = i + 1; j < size; j++) {
      cost_delta += diff_i[sol_1d[j]];
      if (cost_delta > best_delta) {
        best_delta = cost_delta;
        best_from = i;
        best_to = j;
        if (is_first) {
          goto end;
        }
      }
    }
  }

end:
  if (best_delta > 0) {
    // apply the insertion by shifting the elements in between.
    const size_t moved = sol_1d[best_from];
    if (best_from < best_to) {
      memmove(&sol_1d[best_from], &sol_1d[best_from + 1],
              (best_to - best_from) * sizeof(*sol_1d));
    } else {
      memmove(&sol_1d[best_to + 1], &sol_1d[best_to],
              (best_from - best_to) * sizeof(*sol_1d));
    }
    sol_1d[best_to] = moved;
  }

  assert(best_delta == (t_delta_cost)computeCost(cost_mat_2d, sol_1d, size) -
                           (t_delta_cost)assert_cost_before);
  return best_delta;
}

size_t *sol_start_random(const t_mat_cell *const mat, size_t n_columns) {
  DPRINTF("executing sol_start_random\n");

  size_t *new_random_vector = generate_rand_no_rep_array(n_columns);

  return new_random_vector;
}

size_t *sol_start_cw(const t_mat_cell *const cost_mat_2d, size_t size) {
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

t_delta_cost lop_iter_impr(
    const t_mat_cell *const cost_mat_2d, const size_t mat_cost_dim,
    size_t *const sol_1d, const enum pivot_enum pivot_rule,
    const t_fptr_delta_neigh_exploration fptr_cost_delta_neig_exploration) {

#ifndef NDEBUG
  const t_cost assert_cost_before =
      computeCost(cost_mat_2d, sol_1d, mat_cost_dim);
#endif

  size_t *const new_sol_1d = malloc(mat_cost_dim * sizeof(size_t));
  memcpy(new_sol_1d, sol_1d, mat_cost_dim * sizeof(size_t));

  t_delta_cost delta_total = 0;
  t_delta_cost neighb_delta = fptr_cost_delta_neig_exploration(
      cost_mat_2d, new_sol_1d, mat_cost_dim, pivot_rule);

  while (neighb_delta) {
    delta_total += neighb_delta;
    memcpy(sol_1d, new_sol_1d, mat_cost_dim * sizeof(size_t));

    neighb_delta = fptr_cost_delta_neig_exploration(cost_mat_2d, new_sol_1d,
                                                    mat_cost_dim, pivot_rule);
  }
  assert(delta_total ==
         computeCost(cost_mat_2d, sol_1d, mat_cost_dim) - assert_cost_before);

  free(new_sol_1d);
  return delta_total;
}

t_delta_cost vnd_lop(
    const t_mat_cell *const cost_mat_2d, const size_t mat_cost_dim,
    size_t *const sol_1d, const enum pivot_enum pivot_rule,
    const t_fptr_delta_neigh_exploration *const fptr_delta_neigh_exploration,
    const ushort n_neighb_vnd) {

#ifndef NDEBUG
  t_cost assert_cost_before = computeCost(cost_mat_2d, sol_1d, mat_cost_dim);
#endif

  t_delta_cost cost_delta = 0;
  ushort neigb_vnd = 0;
  // try all neighborhood methods in order and start again if there is
  // improvement.
  while (neigb_vnd < n_neighb_vnd && !is_interrupt_requested()) {

    const t_delta_cost new_delta =
        lop_iter_impr(cost_mat_2d, mat_cost_dim, sol_1d, pivot_rule,
                      fptr_delta_neigh_exploration[neigb_vnd]);
    cost_delta += new_delta;
    assert(new_delta >= 0);

    if (new_delta && neigb_vnd > 0) {
      neigb_vnd = 0;
      // PVERB("Found a new optimization of %d with neighborhood method %u\n",
      //       new_delta, k_neighb);
    } else {
      // PVERB("No improvement with neighborhood method %u\n", k_neighb);
      neigb_vnd++;
    }
  }
  assert(cost_delta ==
         computeCost(cost_mat_2d, sol_1d, mat_cost_dim) - assert_cost_before);
  return cost_delta;
}
