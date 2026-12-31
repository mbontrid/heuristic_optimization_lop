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

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "arg_parser.h"
#include "instance.h"
#include "lop_types.h"
#include "optimization.h"
#include "optimization2.h"
#include "utilities.h"

int main(int argc, char **argv) {

  DPRINTF("------WARNING-------\n If you see this message, it means that you "
          "are running the debug version of this program. Performances will be "
          "greatly impacted.\n");

  install_interrupt_handler();

  // ---argument parsing----

  init_arguments(&arguments);
  parse_arguments(argc, argv, &arguments);

  PVERB("Verbose activated\n");

  //--- end args passing ----

  /* Read instance file */
  size_t mat_cost_dim = 0;
  t_mat_cell *const cost_mat_2d =
      readInstance(arguments.instance_file, &mat_cost_dim);
  t_lop lop = lop_create(cost_mat_2d, mat_cost_dim);
  PVERB("Data have been read from instance file. Size of instance = %zu.\n\n",
        mat_cost_dim);

  /* initialize random number generator, deterministically based on instance.
   * To do this we simply set the seed to the sum of elements in the matrix,
   so it is constant per-instance, but (most likely) varies between instances
 */
  Seed = (long int)0;
  for (size_t i = 0; i < mat_cost_dim; ++i)
    for (size_t j = 0; j < mat_cost_dim; ++j)
      Seed += (long int)cost_mat_2d[mat_cost_dim * i + j];
  if (arguments.seed > 0) {
    Seed = arguments.seed;
  }
  PVERB("Seed used to initialize RNG: %ld.\n", Seed);

  // ----------------------------------------------------------
  // lop measurement
  // ------------------------------------------------------------

  //////////////////////////////////////
  // generating first solution
  //////////////////////////////////////
  size_t *sol_1d = arguments.fptr_sol_start(&lop);

  t_delta_cost cost = computeCost(&lop, sol_1d);

  // The measured time and the time limit start here for all the algorithms.
  set_result_clock();
  if (arguments.time_limit > 0) {
    set_time_limit(arguments.time_limit);
  }

  if (arguments.algo == VND) {

    PVERB("Running variable neighborhood descent algorithm with pivot rule %s "
          "and %zu neighborhood(s).\n",
          arguments.vnd.pivot_rule == FIRST  ? "first"
          : arguments.vnd.pivot_rule == BEST ? "best"
                                             : "continue",
          arguments.vnd.n_neighb);

    cost += vnd_lop(&lop, sol_1d, &arguments.vnd);

  } else if (arguments.algo == ILS) {

    PVERB("Running iterated local search algorithm\n");

    cost += ils(&lop, sol_1d, cost, &arguments.ils, &arguments.vnd);

  } else if (arguments.algo == MEMETIC) {

    PVERB("Running memetic algorithm\n");
    cost = memetic(&lop, sol_1d, &arguments.memetic, &arguments.vnd);
  }

  //////////////////////////////////////////////////////////////////////////////
  // print results
  //////////////////////////////////////////////////////////////////////////////
  result_printer(cost, sol_1d, mat_cost_dim, true);

  if (cost != computeCost(&lop, sol_1d)) {
    fprintf(stderr,
            "Error: the cost of the solution found is not consistent with the "
            "cost matrix.\n");
  }

  // most important assert
  assert(cost == computeCost(&lop, sol_1d));

  free(sol_1d);
  lop_free(&lop);
  return 0;
}
