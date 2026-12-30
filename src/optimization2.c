#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arg_parser.h"
#include "optimization.h"
#include "optimization2.h"
#include "utilities.h"

///////////////////////////////////////////////////////////////////////////////
/// Iterated local search
///////////////////////////////////////////////////////////////////////////////

bool is_acceptable(const t_delta_cost delta, const t_cost worse) {
  return delta > -(t_delta_cost)worse;
}

t_delta_cost ils(const t_lop *const lop, size_t *const sol_1d,
                 const t_cost start_cost, const t_ils_params *const params,
                 const t_vnd_params *const vnd) {
  if (params->perturb_rate <= 0 || params->perturb_rate > 1) {
    fprintf(stderr, "Error: perturb_rate must be in ]0 ,1]\n");
    exit(EXIT_FAILURE);
  }
  assert(params->n_try > 0);
  assert(start_cost == computeCost(lop, sol_1d));

  const size_t sol_bytes = lop->size * sizeof(*sol_1d);
  t_delta_cost total_delta = vnd_lop(lop, sol_1d, vnd);

  size_t *const new_sol_1d = malloc(sol_bytes);
  assert(new_sol_1d);

  result_printer(total_delta + start_cost, sol_1d, lop->size, false);

  size_t try = 0;
  while (try++ < params->n_try && !is_interrupt_requested()) {
    // perturb the current solution, then apply the local search on it.
    memcpy(new_sol_1d, sol_1d, sol_bytes);
    t_delta_cost delta =
        rand_swaps_with_delta(lop, new_sol_1d, params->perturb_rate);
    delta += vnd_lop(lop, new_sol_1d, vnd);

    PVERB("delta=%ld | delta_delta=%ld | try=%zu/%zu\n", total_delta, delta,
          try, params->n_try);
    if (is_acceptable(delta, params->worse)) {
      memcpy(sol_1d, new_sol_1d, sol_bytes);
      total_delta += delta;
      result_printer(total_delta + start_cost, sol_1d, lop->size, false);
      try = 0;
    }
  }

  free(new_sol_1d);
  return total_delta;
}

///////////////////////////////////////////////////////////////////////////////
/// Population
///////////////////////////////////////////////////////////////////////////////

/** Pointer to the solution of the individual i. */
static size_t *get_sol(const t_population *const pop, const size_t i) {
  return &pop->sols_2d[i * pop->size];
}

static bool is_in_population(const t_population *const pop,
                             const size_t *const sol_1d) {
  return is_array_in_arrays(sol_1d, pop->sols_2d, pop->size, pop->n);
}

#ifndef NDEBUG
/** Check that the costs are right and that all individuals are unique. */
static bool is_population_valid(const t_lop *const lop,
                                const t_population *const pop) {
  for (size_t i = 0; i < pop->n; i++) {
    const t_population previous = {pop->sols_2d, pop->cost_1d, i, pop->size};
    if (pop->cost_1d[i] != computeCost(lop, get_sol(pop, i)) ||
        is_in_population(&previous, get_sol(pop, i))) {
      return false;
    }
  }
  return true;
}
#endif

void populate(const t_lop *const lop, const t_vnd_params *const vnd,
              t_population *const pop, const size_t n_population) {
  assert(pop->n <= n_population);

  for (; pop->n < n_population; pop->n++) {
    size_t *const sol_1d = get_sol(pop, pop->n);
    for (size_t i = 0; i < pop->size; i++) {
      sol_1d[i] = i;
    }

    size_t n_replicate = 0;

    // generate local optimums until one is not already in the population.
    // Notice that the VND is applied without the Chenery and Watanabe
    // initialization.
    do {
      if (n_replicate++ >= MAX_REPLICATE) {
        return;
      }
      randomize_vector(sol_1d, pop->size);
      vnd_lop(lop, sol_1d, vnd);
    } while (is_in_population(pop, sol_1d));

    pop->cost_1d[pop->n] = computeCost(lop, sol_1d);
  }
  assert(is_population_valid(lop, pop));
}

void select_n_best(t_population *const best, const t_population *const all) {
  assert(best->n <= all->n);
  const size_t size = all->size;

  size_t *const best_id_1d =
      get_n_best_sorted_cost(all->cost_1d, best->n, all->n);

  // best and all can overlap, so the selection is first made in new memory.
  size_t *const sols_2d = malloc(best->n * size * sizeof(*sols_2d));
  t_cost *const cost_1d = malloc(best->n * sizeof(*cost_1d));
  assert(sols_2d);
  assert(cost_1d);
  for (size_t i = 0; i < best->n; i++) {
    memcpy(&sols_2d[i * size], get_sol(all, best_id_1d[i]),
           size * sizeof(*sols_2d));
    cost_1d[i] = all->cost_1d[best_id_1d[i]];
  }
  memcpy(best->sols_2d, sols_2d, best->n * size * sizeof(*sols_2d));
  memcpy(best->cost_1d, cost_1d, best->n * sizeof(*cost_1d));

  free(best_id_1d);
  free(sols_2d);
  free(cost_1d);
}

///////////////////////////////////////////////////////////////////////////////
/// Crossover and mutation
///////////////////////////////////////////////////////////////////////////////

/** Remove and return a random element of the array. */
static size_t pop_random(size_t *const array, size_t *const n) {
  const size_t i = randInt(0, *n - 1);
  const size_t value = array[i];
  array[i] = array[--(*n)];
  return value;
}

t_delta_cost dpx_crossover(const t_lop *const lop, size_t *const p1_offspring,
                           const size_t *const p2) {
  assert(p1_offspring);
  assert(p2);
#ifndef NDEBUG
  const t_cost assert_cost_before = computeCost(lop, p1_offspring);
#endif

  // positions at which the two parents are different.
  size_t *const positions = malloc(lop->size * sizeof(*positions));
  assert(positions);
  size_t n_positions = 0;
  for (size_t i = 0; i < lop->size; i++) {
    if (p1_offspring[i] != p2[i]) {
      positions[n_positions++] = i;
    }
  }

  // swap these positions by random pairs.
  t_delta_cost delta = 0;
  while (n_positions > 2) {
    const size_t i = pop_random(positions, &n_positions);
    const size_t j = pop_random(positions, &n_positions);
    delta += cost_if_swap_delta(lop, p1_offspring, i, j);
    swap(p1_offspring, i, j);
  }

  free(positions);
  assert((t_delta_cost)assert_cost_before + delta ==
         (t_delta_cost)computeCost(lop, p1_offspring));
  return delta;
}

t_delta_cost ob_crossover(const t_lop *const lop, size_t *const p1_offspring,
                          const size_t *const p2, const float cross_rate) {
  const size_t size = lop->size;
  const size_t n_cross = (size_t)(cross_rate * size);
  assert(p1_offspring);
  assert(p2);
  assert(cross_rate >= 0 && n_cross < size);
  assert(get_max_array(p1_offspring, size) < size);
  assert(get_max_array(p2, size) < size);
#ifndef NDEBUG
  const t_cost assert_cost_before = computeCost(lop, p1_offspring);
#endif

  // select n_cross random positions, and the elements of parent 1 at them.
  size_t *const selected_positions = generate_rand_no_rep_array(size);
  bool *const is_selected_value = calloc(size, sizeof(*is_selected_value));
  // position_of[v]: current position of the element v in the offspring.
  size_t *const position_of = malloc(size * sizeof(*position_of));
  assert(selected_positions);
  assert(is_selected_value);
  assert(position_of);
  for (size_t i = 0; i < n_cross; i++) {
    is_selected_value[p1_offspring[selected_positions[i]]] = true;
  }
  for (size_t i = 0; i < size; i++) {
    position_of[p1_offspring[i]] = i;
  }
  ascending_sort(selected_positions, n_cross);

  // go through the selected elements in the order of parent 2, and put each one
  // at the next selected position. Only selected elements are moved.
  t_delta_cost delta = 0;
  size_t n_done = 0;
  for (size_t i = 0; i < size && n_done < n_cross; i++) {
    const size_t value = p2[i];
    if (is_selected_value[value]) {
      const size_t to = selected_positions[n_done++];
      const size_t from = position_of[value];
      delta += cost_if_swap_delta(lop, p1_offspring, from, to);
      swap(p1_offspring, from, to);
      position_of[p1_offspring[from]] = from;
      position_of[value] = to;
    }
  }

  free(position_of);
  free(is_selected_value);
  free(selected_positions);
  assert((t_delta_cost)assert_cost_before + delta ==
         (t_delta_cost)computeCost(lop, p1_offspring));
  return delta;
}

void crossover(const t_lop *const lop, const t_vnd_params *const vnd,
               const t_population *const pop, t_population *const offspring,
               const size_t n_crossover, const float cross_rate) {
  if (pop->n < 2) {
    return; // two different parents are needed.
  }

  for (size_t cross_id = 0; cross_id < n_crossover; cross_id++) {
    size_t *const sol_1d = get_sol(offspring, offspring->n);
    t_delta_cost cost;
    size_t n_replicate = 0;

    // generate solutions until one is new.
    do {
      if (n_replicate >= MAX_REPLICATE) {
        return;
      }
      // select two different random parents.
      size_t p1;
      size_t p2;
      do {
        p1 = randInt(0, pop->n - 1);
        p2 = randInt(0, pop->n - 1);
      } while (p1 == p2);

      memcpy(sol_1d, get_sol(pop, p1), pop->size * sizeof(*sol_1d));
      cost = pop->cost_1d[p1];
      cost += ob_crossover(lop, sol_1d, get_sol(pop, p2), cross_rate);
      // One more random swap at each replicate, to avoid generating the same
      // solution over and over again.
      cost +=
          rand_swaps_with_delta(lop, sol_1d, (float)n_replicate++ / pop->size);
      cost += vnd_lop(lop, sol_1d, vnd);
    } while (is_in_population(pop, sol_1d) ||
             is_in_population(offspring, sol_1d));

    offspring->cost_1d[offspring->n++] = cost;
  }
}

void mutation(const t_lop *const lop, const t_vnd_params *const vnd,
              const t_population *const pop, t_population *const offspring,
              const size_t n_mutation, const float mutation_rate) {

  for (size_t mut_id = 0; mut_id < n_mutation; mut_id++) {
    size_t *const sol_1d = get_sol(offspring, offspring->n);
    t_delta_cost cost;
    size_t n_replicate = 0;

    // generate solutions until one is new.
    do {
      if (n_replicate >= MAX_REPLICATE) {
        return;
      }
      const size_t parent = randInt(0, pop->n - 1);

      memcpy(sol_1d, get_sol(pop, parent), pop->size * sizeof(*sol_1d));
      cost = pop->cost_1d[parent];
      // The mutation rate increases at each replicate, to avoid generating the
      // same solution over and over again.
      cost += rand_swaps_with_delta(lop, sol_1d,
                                    mutation_rate + 0.01 * n_replicate++);
      cost += vnd_lop(lop, sol_1d, vnd);
    } while (is_in_population(pop, sol_1d) ||
             is_in_population(offspring, sol_1d));

    offspring->cost_1d[offspring->n++] = cost;
  }
}

void generate_offspring(const t_lop *const lop,
                        const t_memetic_params *const params,
                        const t_vnd_params *const vnd,
                        const t_population *const pop,
                        t_population *const offspring) {
  assert(params->cross_rate_mut >= 0 && params->cross_rate_mut <= 1);

  const size_t n_crossover =
      (size_t)(params->cross_rate_mut * params->n_offspring);
  const size_t n_mutation = params->n_offspring - n_crossover;

  offspring->n = 0;
  crossover(lop, vnd, pop, offspring, n_crossover, params->cross_rate);
  mutation(lop, vnd, pop, offspring, n_mutation, params->mutation_rate);
}

///////////////////////////////////////////////////////////////////////////////
/// Memetic algorithm
///////////////////////////////////////////////////////////////////////////////

t_cost memetic(const t_lop *const lop, size_t *const sol_1d,
               const t_memetic_params *const params,
               const t_vnd_params *const vnd) {
  const size_t size = lop->size;
  const size_t n_population = params->n_population;
  const size_t n_max = n_population + params->n_offspring;
  assert(size > 1);
  assert(n_population > 0);
  assert(params->n_offspring > 0);
  assert(params->mutation_rate >= 0 && params->mutation_rate <= 1);

  // The population and the offspring are two consecutive parts of all, so that
  // the best individuals can be selected from both at once.
  t_population all = {
      .sols_2d = calloc(n_max * size, sizeof(*all.sols_2d)),
      .cost_1d = calloc(n_max, sizeof(*all.cost_1d)),
      .n = 0,
      .size = size,
  };
  assert(all.sols_2d);
  assert(all.cost_1d);
  t_population pop = {
      .sols_2d = all.sols_2d, .cost_1d = all.cost_1d, .n = 0, .size = size};

  // The initial solution is the first individual.
  PVERB("Populating initial population\n");
  memcpy(pop.sols_2d, sol_1d, size * sizeof(*sol_1d));
  pop.cost_1d[0] = computeCost(lop, sol_1d);
  pop.n = 1;
  populate(lop, vnd, &pop, n_population);
  select_n_best(&pop, &pop); // the best individual is always the first one.
  result_printer(pop.cost_1d[0], pop.sols_2d, size, false);

  t_cost best_cost = pop.cost_1d[0];
  float mean_cost = get_mean(pop.cost_1d, pop.n);
  float best_mean_cost = mean_cost;
  size_t mean_try = 0;
  size_t diversi_try = 0;
  size_t gen = 0;
  while (diversi_try < params->n_diversi_try && !is_interrupt_requested()) {

    PVERB("Generating offspring\n");
    // The offspring directly follow the population, which can have fewer than
    // n_population individuals.
    t_population offspring = {.sols_2d = get_sol(&all, pop.n),
                              .cost_1d = &all.cost_1d[pop.n],
                              .n = 0,
                              .size = size};
    generate_offspring(lop, params, vnd, &pop, &offspring);
    all.n = pop.n + offspring.n;
    assert(is_population_valid(lop, &all));

    // The individuals are now sorted by descending cost.
    PVERB("Selecting %zu best\n", n_population);
    pop.n = min(n_population, all.n);
    select_n_best(&pop, &all);

    if (pop.cost_1d[0] > best_cost) {
      best_cost = pop.cost_1d[0];
      result_printer(best_cost, pop.sols_2d, size, false);
      diversi_try = 0;
      mean_try = 0;
    }

    const float previous_mean_cost = mean_cost;
    mean_cost = get_mean(pop.cost_1d, pop.n);
    if (mean_cost > previous_mean_cost) {
      mean_try = 0;
      if (mean_cost > best_mean_cost) {
        best_mean_cost = mean_cost;
        diversi_try = 0;
      }
    } else if (mean_try++ >= params->n_mean_try) {
      // The population is stuck: keep only the best individual and regenerate
      // the others.
      PVERB("Diversifying population\n");
      mean_try = 0;
      diversi_try++;
      pop.n = 1;
      populate(lop, vnd, &pop, n_population);
    }

    PVERB("gen=%zu | mean_pop_cost=%f | best_mean_pop_cost=%f | "
          "best_cost=%u | mean_try=%zu/%zu | "
          "diversity_try=%zu/%zu\n",
          gen, mean_cost, best_mean_cost, best_cost, mean_try,
          params->n_mean_try, diversi_try, params->n_diversi_try);
    gen++;
  }

  // The best individual is always the first one.
  memcpy(sol_1d, pop.sols_2d, size * sizeof(*sol_1d));
  assert(best_cost == computeCost(lop, sol_1d));

  free(all.sols_2d);
  free(all.cost_1d);
  return best_cost;
}
