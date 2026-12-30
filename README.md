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

All Iterative improvement and variable neighborhood descent algorithms are in `optimization.c` and `optimazation.h`. All SLS implementations are in `optimization2.c` and `optimization2.h`. The main function is in `main.c`. The source code files are fully documented with headers and comments.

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

- **Faster `exchange` and `insert`: O(n²) per neighborhood scan instead of O(n³).** Each candidate move used to call `cost_if_swap_delta`, which is O(n). `init_diff_matrix` now precomputes `diff[a][b] = cost[b][a] - cost[a][b]` once per instance, and each candidate is evaluated in O(1) from running sums. `exchange` evaluates the same moves in the same order, so its results are unchanged.
- **`insert` is now the standard insert neighborhood** (every element to every other position). Before, half of the scan moved two elements at once, and moving an element forward by more than one position was never tried. Results using `insert` therefore change.
- **Fixed the initial population of the memetic algorithm.** Only `size` bytes of the starting solution were copied, instead of `size * sizeof(size_t)`. The first individual was an invalid permutation associated with the cost of a valid one.

`init_diff_matrix` must be called before `cost_delta_exchange` or `cost_delta_insert` (done in `main.c`).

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

### Known issue

`mutation` does not compare its solutions with those generated by `crossover`, so an offspring can be duplicated. On very small instances, this triggers an assert in `offspring` with `lop_debug`.

## TODO

- [x] documentation : document the code in headers source code files.
- [ ] refactor: Make struct to reduce the insane number of parameters of some functions.
- [ ] documentation : Explain the source code files structure.
