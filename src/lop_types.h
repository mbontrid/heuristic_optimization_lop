#ifndef _LOP_TYPES_H_
#define _LOP_TYPES_H_

#include <stdbool.h>
#include <stddef.h>

#include "utilities.h"

#define MAX_NEIGHB 10

/**
 * @brief Instance of the linear ordering problem. Create it with lop_create.
 */
typedef struct {
  /** Cost matrix of shape (size, size) flattened to 1d. */
  t_mat_cell *cost_mat_2d;
  /** diff_mat_2d[size * a + b] = cost[b][a] - cost[a][b], i.e. the cost delta
   * when the element a goes from directly before b to directly after b. */
  int *diff_mat_2d;
  /** Number of elements to order. */
  size_t size;
} t_lop;

/** Generate an initial solution. The caller has to free it. */
typedef size_t *(*t_fptr_sol_start)(const t_lop *lop);

/** Search a neighborhood of sol_1d, apply the improvement found to sol_1d and
 * return its cost delta (0 if there is none). */
typedef t_delta_cost (*t_fptr_neighb)(const t_lop *lop, size_t *sol_1d,
                                      bool is_first);

/**
 * @brief Parameters of the variable neighborhood descent. This is the local
 * search used by all the algorithms.
 */
typedef struct {
  enum pivot_enum pivot_rule;
  /** Neighborhoods to explore, in order. */
  t_fptr_neighb neighb_1d[MAX_NEIGHB];
  size_t n_neighb;
} t_vnd_params;

/**
 * @brief Parameters of the iterated local search.
 */
typedef struct {
  /** Rate of random swaps applied to escape a local optimum, in ]0, 1]. */
  float perturb_rate;
  /** Number of successive rejected solutions before stopping. */
  size_t n_try;
  /** A new solution is accepted if it is worse by less than this cost. */
  t_cost worse;
} t_ils_params;

/**
 * @brief Parameters of the memetic algorithm.
 */
typedef struct {
  /** Number of individuals kept after each generation. */
  size_t n_population;
  /** Number of new individuals at each generation. */
  size_t n_offspring;
  /** Number of diversifications without improvement before stopping. */
  size_t n_diversi_try;
  /** Number of generations without improvement of the mean cost before
   * diversifying. */
  size_t n_mean_try;
  /** Share of the offspring made by crossover, in [0, 1]. The rest is made by
   * mutation. */
  float cross_rate_mut;
  /** Share of the positions reordered by a crossover, in [0, 1[. */
  float cross_rate;
  /** Rate of random swaps applied by a mutation, in [0, 1]. */
  float mutation_rate;
} t_memetic_params;

/**
 * @brief Set of solutions and their cost. The individual i is stored at
 * sols_2d[i * size] and has the cost cost_1d[i].
 */
typedef struct {
  size_t *sols_2d;
  t_cost *cost_1d;
  /** Number of individuals currently stored. */
  size_t n;
  /** Number of elements in each individual. */
  size_t size;
} t_population;

#endif // _LOP_TYPES_H_
