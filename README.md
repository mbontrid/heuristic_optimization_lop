# Heuristic Optimization: LOP

This project implement different algorithms to find good solutions to the linear ordering problem (LOP).

Available algorithms:

- iterative improvement
- variable neighborhood descent
- iterated local search with perturbation
- memetic algorithm (population based with crossover and mutation)

The project is made of three executables: `analysis.ipynb`, `benchmark_best_known.py` and `lop`.

`analysis.ipynb` call `benchmark_best_known.py` to run the benchmark and then analyze the results.
`benchmark_best_known.py` runs the `lop` executable and save the results in a csv file in `data/output/`. The results of `lop` are retrieved by regex on stdout.

Dependencies: [cmake](https://cmake.org/download/) and [uv](https://uvlang.io/).

Direct analysis:
(this can take hours if there is not already results csv in data/output/)

```bash
uv run --with jupyter jupyter-lab analysis/analysis.ipynb
```

Benchmark use `--workers <n>` to run benchmark combinations in parallel processe (default to all CPUs minus one; use `1` to run sequentially).
If time measurement is important, run with the minimum number of workers.

## Project structure

- Instances are preferably placed in `data/input/instances/`.
- `best_known.txt` associates each instance with its best known solution. It is used in the benchmark to compute the gap of the solutions found by the algorithms.

## Compile
  
[cmake](https://cmake.org/) is required to compile this project.

```bash
#On the first compilation
cmake -S. -Bbuild
# To compile the target
cmake --build build
```

To clean the repo from all builds.

```bash
rm -rf build/
```

Only use the Makefile if there is compatibility issues with cmake.

## Run

The target has the --help functionality.

```bash
./build/bin/lop --help
```

benchmark_best_know.py has also help :

```bash
uv run analysis/benchmark_best_known.py --help
```

### examples lop executable

#### Iterative improvement lop

```bash
./build/bin/lop -i ./data/input/instances/N-be75eec_150 -s c_and_w -n exchange -p best
```

#### variable neighborhood descent lop

The difference with iterative improvement is just the number of `-n` called.

```bash
 ./build/bin/lop -i ./data/input/instances/N-be75eec_150 -s c_and_w -p first -n transpose -n exchange -n insert -v

```

#### iterated local search

```bash
./build/bin/lop -i ./data/input/instances/N-be75eec_150 -s c_and_w -p first -n transpose -n exchange -n insert --algo ils --ils_n_try=100 --ils_perturb_rate 0.2 --ils_worst 0 -v
```

#### memetic algorithm

```bash
./build/bin/lop -i ./data/input/instances/N-be75eec_150 -s random -p best -n transpose -n exchange -n insert -a memetic --meme_pop=20 --meme_offspring=10 --meme_mut_rate=0.1 --meme_mean_try=10 --meme_divers_try=3 --meme_cross_rate=0.5 --meme_cross_rate_mut=0.8 -v
```

If you want maximum verbosity (poor performance with debug):

```bash
./build/bin/lop_debug -i ./data/input/instances/N-be75eec_150 -s random -p best -n transpose -n exchange -n insert -a memetic --meme_pop=20 --meme_offspring=10 --meme_mut_rate=0.2 --meme_mean_try=100 --meme_divers_try=10 --meme_cross_rate=0.5 --meme_cross_rate_mut=0.8 -v -r
```

## development

The debug target has flag and verbose compiled with it `(-Og)`. It is far more verbose and there is great number of high complexity asserts.

Build debug target:

```bash
#On the first compilation and each folder modification and file addition.
cmake -S. -Bbuild
# to compile the debug target
cmake --build build --target lop_debug
```

To run the debug:

```bash
./build/bin/lop_debug -i ./data/input/instances/N-be75eec_150 -s c_and_w -n insert -p best

```

## Documentation

### files

#### src

All Iterative improvement and variable neighborhood descent algorithms are in `optimization.c` and `optimazation.h`. All SLS implementations are in `optimization2.c` and `optimization2.h`. The structures shared by all the algorithms are in `lop_types.h`. The main function is in `main.c`. The source code files are fully documented with headers and comments.

#### analysis

Benchmark and graph generation scripts are written in python and jupyter.

#### data

Input is where the instances and best known solutoin are stored. Output is where the benchmark results are stored.

### Output

All output of the executables are in stdout. The results is printed at the end of the execution unless the '--result' flag is set. In this case, all improving results and time are printed in stdout. Ideal for benchmarking.

The result can be exctracted with the regex:

```regex
r"RESULT\s+cost=(?P<cost>\d+)\s+time=(?P<time>[0-9.eE+-]+)\s+solution=(?P<solution>[\d+\s]+)"
```

## Performance and correctness changes

> The results in `data/output/` and in the report were produced **before** these changes. The benchmarks must be run again to be comparable with the current code.

### What changed

- **Faster `exchange` and `insert`: O(n²) per neighborhood scan instead of O(n³).** Each candidate move used to call `cost_if_swap_delta`, which is O(n). A matrix of differences now holds `diff[a][b] = cost[b][a] - cost[a][b]`, computed once per instance (see `lop_create`), and each candidate is evaluated in O(1) from running sums. `exchange` evaluates the same moves in the same order, so its results are unchanged.
- **`insert` is now the standard insert neighborhood** (every element to every other position). Before, half of the scan moved two elements at once, and moving an element forward by more than one position was never tried. Results using `insert` therefore change.
- **Fixed the initial population of the memetic algorithm.** Only `size` bytes of the starting solution were copied, instead of `size * sizeof(size_t)`. The first individual was an invalid permutation associated with the cost of a valid one.

### Measurements

`N-be75eec` instances, CMake release build, AMD Ryzen 5 3500U. Median of 3 runs for the first four rows, a single run for ILS and memetic. A higher cost is better.

| Run | Time before | Time after | Speedup | Cost before | Cost after |
| --- | --- | --- | --- | --- | --- |
| exchange, best, random, n=150 | 0.186 s | 0.006 s | 31x | 3373535 | 3373535 |
| insert, best, random, n=150 | 0.296 s | 0.007 s | 41x | 3369650 | 3391594 |
| insert, best, random, n=250 | 2.985 s | 0.038 s | 79x | 8608385 | 8646043 |
| insert, first, random, n=250 | 2.929 s | 0.077 s | 38x | 8496667 | 8653701 |
| ILS, first, c_and_w, n=150 | 3.095 s | 0.243 s | 13x | 3406291 | 3452602 |
| memetic, first, random, n=150 | 26.349 s | 0.596 s | 44x | 3462552 | 3469827 |

ILS and memetic use `transpose`, `exchange`, `insert`, with these parameters:

- ILS: `--ils_n_try=5 --ils_perturb_rate 0.2`
- memetic: `--meme_pop=5 --meme_offspring=4 --meme_mean_try=1 --meme_divers_try=1`

Except for `exchange`, the search follows a different path than before, so the speedup also includes a different number of iterations.

## Refactoring and duplicated offspring fix

### Bug fixed

In the memetic algorithm, `mutation` did not compare its solutions with those generated by `crossover` in the same generation, so the population could contain the same individual twice. Now `crossover` and `mutation` add their solutions to the same `offspring` population, and each new solution is compared with everything already in it.

This changes the results of memetic runs in which such a duplicate appeared. The other algorithms are not affected.

### Structures instead of long parameter lists

The new file `lop_types.h` contains the structures shared by all the algorithms:

| Structure | Content |
| --- | --- |
| `t_lop` | Problem instance: cost matrix, matrix of differences, size |
| `t_vnd_params` | Local search: pivot rule and list of neighborhoods |
| `t_ils_params` | Parameters of the iterated local search |
| `t_memetic_params` | Parameters of the memetic algorithm |
| `t_population` | Solutions, their costs and their number |

For example, `memetic` goes from 13 parameters to 4:

```c
t_cost memetic(const t_lop *lop, size_t *sol_1d,
               const t_memetic_params *params, const t_vnd_params *vnd);
```

### Other changes

- `lop_create` and `lop_free` replace `init_diff_matrix` and `free_diff_matrix`. The matrix of differences is now part of `t_lop` instead of being a global variable.
- `struct arguments` directly contains the parameter structures, which are passed as they are to the algorithms.
- Renamed `is_accetp_worse` to `is_acceptable`, and `offspring` to `generate_offspring`.
- Removed `diversification`, which only called `populate`, and the unused fields and enums for the neighborhood and the starting solution.
- `lop_iter_impr` no longer copies the solution at each step, as the neighborhood functions only modify it when they improve it.
- Giving more than 10 neighborhoods is now an error in the release build too. Before, it wrote out of bounds.
- Shortened the repeated debug checks, and updated the documentation of the functions in the headers.

The command line options and the output format are unchanged.

### Verification

The refactored code was compared with the previous code to which only the bug fix was added. All improvement steps (`--result`), costs and solutions are identical on 77 runs on real instances (n=150; iterative improvement, VND, ILS and memetic) and 48 memetic runs on small random instances (n=30 to 50). On these 48 runs, `lop_debug` aborted 47 times before the fix, and never after. Execution times are similar.

## Crossover, default neighborhood and endless loop fixes

### What changed

- **`ob_crossover` is now the order-based crossover described in its documentation.** Before, it swapped the element at position `i` of the offspring instead of the selected element `p2[i]`, so the selected elements did not follow their order in the second parent. Now each selected element is put at the next selected position, in the order of the second parent, and the other elements do not move. **All memetic results using crossover change.**
- **`exchange` is really the default neighborhood.** Without any `-n` option, no neighborhood was explored and the initial solution was returned.
- **The memetic algorithm always ends.** It looped forever if the instance had fewer distinct local optima than the population needed. `populate`, `crossover` and `mutation` now give up on finding a new solution after `MAX_REPLICATE` (1000) duplicates in a row. The population is then smaller than requested, but never contains duplicates. `--meme_pop=1` also works: only mutation is used, as a crossover needs two parents.

### Verification

- `ob_crossover` gives the same solution as an independent implementation of the documented operator, with the right cost delta, in 3000 random cases (n=5 to 44).
- With only the last two fixes, 55 memetic runs (n=30 to 150) are identical to the previous code: the limit does not affect normal runs.
- With all the fixes, 70 iterative improvement, VND and ILS runs on real instances are identical to the previous code.
- Memetic runs with n=3, 5 and 12 now end in less than 2 seconds. `lop_debug` passes on them and on 48 runs with n=30 to 50.

### Effect of the crossover fix on quality

One run on each of 20 instances (n=150), with `-s random -p first -n transpose -n exchange -n insert -a memetic --meme_pop=8 --meme_offspring=6 --meme_mean_try=2 --meme_divers_try=1`: 12 better, 8 worse, +0.03% of cost on average. This is too small to conclude that the fixed crossover is better. The mean time goes from 2.17 s to 2.33 s.

The memetic measurement in "Performance and correctness changes" was made before this fix. The memetic benchmarks, the parameter tuning, and the comparison between the DPX and OB crossovers in the report also used the previous crossover, and must be done again.

## Benchmark of the SLS algorithms (assignment 2)

`analysis/assignment2.py` is a [marimo](https://marimo.io/) notebook that runs all the experiments of the second assignment and analyses them. It needs `cmake`, `uv` (which installs the Python dependencies) and, to tune the parameters, [R](https://www.r-project.org/) with the package [irace](https://mlopez-ibanez.github.io/irace/). The solver is built automatically.

```bash
# install irace (once). USE_BUNDLED_LIBUV avoids the need for libuv-devel.
mkdir -p "$(Rscript -e 'cat(Sys.getenv("R_LIBS_USER"))')"
USE_BUNDLED_LIBUV=1 Rscript -e 'install.packages("irace", lib = Sys.getenv("R_LIBS_USER"), repos = "https://cloud.r-project.org")'
```

```bash
# check that everything works (one or two minutes, the results are meaningless)
uv run analysis/assignment2.py --quick
# complete benchmark, without interface
uv run analysis/assignment2.py
# same, with the old grid of parameters instead of irace
uv run analysis/assignment2.py --tuner grid
# other cut-off factor than the 500 of the assignment
uv run analysis/assignment2.py --time-factor 100
# interactive, in the browser
uvx marimo edit --sandbox analysis/assignment2.py
```

### Experiments

| Step | Content |
| --- | --- |
| Termination criterion | Average time of a full VND on the instances of size 150, × 500 |
| Parameters | irace, 2000 runs per algorithm on separate instances (or a small grid on 4 instances). The best ones are used in the next steps |
| Deviation | One run per algorithm on each of the 39 instances of size 150 |
| Correlation | Scatter plot, Pearson and Spearman coefficients |
| Tests | Wilcoxon signed-rank and paired Student t-test |
| Run-time distributions | 25 seeds on the first two instances, 10 × the cut-off, for 0.1, 0.25, 0.5 and 1% from the best known |

The tables (CSV) and figures (SVG) are written in `data/output/assignment2/irace/`, or directly in `data/output/assignment2/` with `--tuner grid`, so the results of the two methods can be compared.

The cut-off factor (500 in the assignment) can be changed in the settings or with `--time-factor <n>`. It applies to the tuning and to the final benchmark, and the run-time distributions keep 10 × the cut-off. The results of another factor are written in `data/output/assignment2/factor_<n>/`, so they never replace those of the assignment. `--quick` always uses 10.

### Parameter tuning with irace

irace samples configurations, runs them on more and more instances, drops those that a Friedman test shows to be worse, and samples new ones around the best. The files are in `analysis/irace/`:

| File | Content |
| --- | --- |
| `parameters-ils.txt`, `parameters-memetic.txt` | Parameters and their ranges |
| `scenario.txt` | Options of irace (seed, statistical test) |
| `target-runner` | Runs one configuration on one instance for irace |
| `tune.R` | Starts irace and saves the best configurations |

- **Tuned parameters.** ILS: pivoting rule, neighborhoods, initial solution, perturbation rate, acceptance of worse solutions. Memetic: pivoting rule, neighborhoods, size of the population, number of offspring, share made by crossover, crossover rate, mutation rate, generations before a diversification. The crossover operator is not tuned, because the solver has no option to select DPX.
- **Acceptance of worse solutions** (`ils_worst_pct`) is a percentage of the cost found by a VND on the instance, converted to `--ils_worst`. The costs go from 10^5 to 10^7, so one absolute value cannot suit all the instances.
- **Separate instances.** Tuning on the instances of the final benchmark would favor the tuned algorithms. The 39 tuning instances are therefore cut out of the instances of size 250, by keeping 150 random rows and the same columns. They come from the same tables as the instances of size 150, so they are similar, but they are different matrices.
- **Minimized value.** Deviation (%) from the cost of a VND, as the best known solutions of the tuning instances are not known. It is negative when the algorithm is better than the VND.
- **Duration.** Each run uses the same cut-off as the final benchmark, because a shorter one could favor configurations that are only good at the beginning. 2000 runs per algorithm take about 6 hours in total with 3 workers and a cut-off of 16 s. `--tuning-budget <n>` changes the number of runs (at least 300), and the notebook shows the estimated duration under its settings.
- **Interruption.** Finished runs are saved in `irace_runs.jsonl`. After an interruption, the same command replays them and continues.

In the output directory, `tuning_*.csv` contains the final configurations (best first), `irace_*.txt` the log of irace and `irace_*.Rdata` its complete results, which can be opened in R with `irace::read_logfile`.

The command line of the solver is built in `analysis/lop_solver.py`, used by both the notebook and `target-runner`.

### Parallel runs

One solver process is started per thread. The default is the number of physical cores minus one, and `--workers <n>` changes it. To keep the comparison fair, the time limit is in CPU time, the runs of the algorithms are mixed in random order, and the VND is timed with the same number of parallel runs. Parallel runs still share the cache and memory of the computer: use `--workers 1` for the strictest conditions, and do not use the computer during the benchmark.

Each finished run is saved, so an interrupted benchmark continues where it stopped. Runs are done again if the source code, the number of workers or the parameters change.

### New options of the solver

- `--seed <n>`: seed of the random number generator. Before, it only depended on the instance, so repetitions were all identical.
- `--time_limit <s>`: CPU time limit. The best solution found is returned.
- `--target <cost>`: ILS and memetic stop when they reach this cost.

The time of ILS and memetic now starts before their first local search, and their first result is also printed with `--result`. Before, the initial VND of the ILS and the whole initial population of the memetic algorithm were not counted. **Times are therefore not comparable with those in the older files of `data/output/`.** The initial population is also sorted, so that its best individual is reported first, which changes the memetic runs.

## TODO

- [x] documentation : document the code in headers source code files.
- [x] refactor: Make struct to reduce the insane number of parameters of some functions.
- [ ] documentation : Explain the source code files structure.
