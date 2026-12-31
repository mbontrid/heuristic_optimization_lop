/*  Heuristic Optimization assignment, 2015.
    Adapted by Jérémie Dubois-Lacoste from the ILSLOP implementation
    of Tommaso Schiavinotto:
    ---
    ILSLOP Iterated Local Search Algorithm for Linear Ordering Problem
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

#ifndef _LO_H_
#define _LO_H_

#include "lop_types.h"
#include "utilities.h"

/**
 * @brief Create a LOP instance and precompute its matrix of cost differences.
 *
 * @param cost_mat_2d Cost matrix, allocated with malloc. It is owned by the
 * instance and freed by lop_free. Cells must fit in an int.
 * @param size Shape (size, size) of cost_mat_2d.
 * @return The LOP instance, to be freed with lop_free.
 */
t_lop lop_create(t_mat_cell *const cost_mat_2d, const size_t size);

/**
 * @brief Free the matrices of a LOP instance.
 */
void lop_free(t_lop *const lop);

/**
 * @brief Compute the cost of a LOP. This method is not efficient as it is of
 * complexity O((n^2)/2). It is only meant to be used when the initial cost is
 * not yet known.
 *
 * @param lop LOP instance.
 * @param sol_1d Ordering (solution) of the LOP instance.
 * @return Sum of the upper right triangle with the sol_1d applied.
 */
t_cost computeCost(const t_lop *const lop, const size_t *const sol_1d);

/**
 * @brief get the cost difference if a neighborhood modification is applied to a
 * solution. Contrary to cost_delta functions, this function is not specific to
 * a swap but can take multiple modifications.
 *
 * @param lop LOP instance.
 * @param sol source solution (neighb_delta is not yet applied on it).
 * @param neighb_delta modification on sol.
 * @return the difference of the cost of sol and cost of sol with neighb_delta
 * applied.
 */
long int get_cost_diff_with_shuffle(const t_lop *const lop,
                                    const size_t *const sol,
                                    const size_t *const neighb_delta);

/**
 * @brief Compute the cost difference IF two elements of a solution are swapped.
 *
 * @param lop LOP instance.
 * @param sol_1d Solution for which the swap is evaluated. It is not modified.
 * @param i index of the first element to swap in sol_1d.
 * @param j index of the second element to swap in sol_1d.
 * @return delta cost of the swap, i.e. cost of sol_1d with i and j swapped -
 * cost of sol_1d.
 */
t_delta_cost cost_if_swap_delta(const t_lop *const lop,
                                const size_t *const sol_1d, const size_t i,
                                const size_t j);

/**
 * @brief Apply random swaps on a solution of a lop.
 *
 * @param lop LOP instance.
 * @param sol_1d Solution, modified in place.
 * @param rate Number of swaps, proportionally to the size of the solution.
 * @return Delta of cost after all swaps.
 */
t_delta_cost rand_swaps_with_delta(const t_lop *const lop, size_t *const sol_1d,
                                   const float rate);

/**
 * @brief Compute the prefix sum of each row of a matrix independently.
 * 0 1 2 3 4 5 -> 0 1 3 6 10 15
 *
 * @param mat Matrix from which to compute the prefix sum on each row.
 * @param n_rows dimension of mat
 * @param n_columns dimension of mat
 * @return A new 2d matrix pointer.
 */
t_mat_cell *prefix_sum_per_row_2d(const t_mat_cell *const mat, size_t n_rows,
                                  const size_t n_columns);

/**
 * @brief Get the number of possible transpose operations on an array.
 */
size_t get_n_transpose(const size_t size);

/**
 * @brief Get the number of possible insert operations on an array.
 */
size_t get_n_inserts(const size_t size);

/**
 * @brief Get the number of possible exchange operations on an array.
 */
size_t get_n_exchange(const size_t size);

/**
 * @brief Search the transpose neighborhood of a solution: swap two
 * adjacent elements (the last and the first ones are considered adjacent).
 * O(n) for the whole neighborhood.
 *
 * @param lop LOP instance.
 * @param sol_1d Solution. The improvement found is applied to it. It is not
 * modified if there is none.
 * @param is_first If true, apply the first improvement found. Otherwise, apply
 * the best one of the neighborhood.
 * @return Cost delta between the new solution and the initial solution.
 */
t_delta_cost cost_delta_transpose(const t_lop *const lop, size_t *const sol_1d,
                                  const bool is_first);

/**
 * @brief Search the exchange neighborhood of a solution: swap any
 * two elements.
 * O(n^2) for the whole neighborhood.
 *
 * @param lop LOP instance.
 * @param sol_1d Solution. The improvement found is applied to it. It is not
 * modified if there is none.
 * @param is_first If true, apply the first improvement found. Otherwise, apply
 * the best one of the neighborhood.
 * @return Cost delta between the new solution and the initial solution.
 */
t_delta_cost cost_delta_exchange(const t_lop *const lop, size_t *const sol_1d,
                                 const bool is_first);

/**
 * @brief Search the insert neighborhood of a solution: move any
 * element to any other position.
 * O(n^2) for the whole neighborhood.
 *
 * @param lop LOP instance.
 * @param sol_1d Solution. The improvement found is applied to it. It is not
 * modified if there is none.
 * @param is_first If true, apply the first improvement found. Otherwise, apply
 * the best one of the neighborhood.
 * @return Cost delta between the new solution and the initial solution.
 */
t_delta_cost cost_delta_insert(const t_lop *const lop, size_t *const sol_1d,
                               const bool is_first);

/**
 * @brief Generate a random ordering (solution) for the lop problem.
 *
 * @param lop LOP instance. Only its size is used.
 * @return A new allocated array with random values ranging from 0 to size-1,
 * without repetition.
 */
size_t *sol_start_random(const t_lop *const lop);

/**
 * @brief Chenery and Watanabe (CW) greedy heuristic.
 *
 * @param lop LOP instance.
 * @return A new allocated array of the CW ordering.
 */
size_t *sol_start_cw(const t_lop *const lop);

/**
 * @brief Iterative improvement: search a single neighborhood until a local
 * optimum is reached.
 *
 * @param lop LOP instance.
 * @param sol_1d Initial solution. The local optimum is stored at this pointer.
 * @param pivot_rule First or best improvement, or continue: with the insert
 * neighborhood, the best insertion of each element is applied and the search
 * continues with the next element, until no element can be improved. The other
 * neighborhoods then use first improvement.
 * @param fptr_neighb Neighborhood to explore.
 * @return Cost delta between the local optimum and the initial solution.
 */
t_delta_cost lop_iter_impr(const t_lop *const lop, size_t *const sol_1d,
                           const enum pivot_enum pivot_rule,
                           const t_fptr_neighb fptr_neighb);

/**
 * @brief Apply the variable neighborhood descent (VND) algorithm to a solution
 * of the lop.
 *
 * In details, it applies lop_iter_impr with each neighborhood in order. If one
 * of them improves the solution, it starts again with the first neighborhood.
 * It stops when no neighborhood can improve the solution.
 *
 * @param lop LOP instance.
 * @param sol_1d Initial solution. The best solution found is stored at this
 * pointer.
 * @param params Pivot rule and neighborhoods to use.
 * @return Cost delta between the best solution found and the initial solution.
 */
t_delta_cost vnd_lop(const t_lop *const lop, size_t *const sol_1d,
                     const t_vnd_params *const params);

#endif
