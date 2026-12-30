#ifndef _ARG_PARSER_H_
#define _ARG_PARSER_H_

#include "lop_types.h"
#include "utilities.h"
#include <argp.h>
#include <stdbool.h>
#include <sys/types.h>

static const char doc[] = "Variable neighborhood descent LOP instance resolver";
static const char args_doc[] = "";

struct arguments {
  bool is_pos_arg;
  char *pos_args[1];
  char *instance_file;
  char *out_file;
  bool verbose;
  bool result;

  /** Seed of the random number generator. 0: computed from the instance. */
  long int seed;
  /** CPU time limit in seconds. 0: no limit. */
  double time_limit;
  /** Stop when a solution reaches this cost. 0: no target. */
  t_cost target;

  enum algo_enum algo;
  t_fptr_sol_start fptr_sol_start;

  t_vnd_params vnd;
  t_ils_params ils;
  t_memetic_params memetic;
};

enum {
  KEY_VERBOSE = 'v',
  KEY_RESULT = 'r',
  KEY_INSTANCE = 'i',
  KEY_PIVOT = 'p',
  KEY_NEIGHB = 'n',
  KEY_SOL_START = 's',
  KEY_ALGO = 'a',

  KEY_ILS_PETURB_RATE = 128,
  KEY_ILS_N_TRY,
  KEY_ILS_WORST,

  KEY_MEMETIC_N_POPULATION,
  KEY_MEMETIC_N_DIVERSI_TRY,
  KEY_MEMETIC_N_MEAN_TRY,
  KEY_MEMETIC_CROSS_RATE_MUT,
  KEY_MEMETIC_N_OFFSPRING,
  KEY_MEMETIC_MUTATION_RATE,
  KEY_MEMETIC_CROSS_RATE,

  KEY_SEED,
  KEY_TIME_LIMIT,
  KEY_TARGET,
};

extern struct arguments arguments;

void init_arguments(struct arguments *args);
void parse_arguments(int argc, char **argv, struct arguments *args);
void verbose_printf(const char *func_name, const char *fmt, ...);

void print_result(const t_cost cost, const float elapsed_seconds,
                  const size_t *const sol, const size_t sol_size);
const bool is_print_result();
void set_result_clock();

/**
 * @brief Report a new best solution. It is printed if the --result option is
 * used, and the algorithm is stopped if the solution reaches the --target cost.
 *
 * @param force Print even without the --result option.
 */
void result_printer(const t_cost cost, const size_t *const sol,
                    const size_t sol_size, const bool force);

#define PVERB(...)                                                             \
  do {                                                                         \
    verbose_printf(__func__, __VA_ARGS__);                                     \
  } while (0)

#endif //_ARG_PARSER_H_
