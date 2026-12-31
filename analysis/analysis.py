# /// script
# requires-python = ">=3.12"
# dependencies = [
#     "marimo",
#     "matplotlib>=3.10.8",
#     "numpy>=2.4.4",
#     "pandas>=3.0.2",
#     "scipy>=1.17.1",
# ]
# ///

import marimo

__generated_with = "0.25.2"
app = marimo.App(width="medium", app_title="LOP: SLS benchmark")


@app.cell
def _():
    import hashlib
    import itertools
    import json
    import os
    import random
    import signal
    import subprocess
    import sys
    import threading
    import time
    import zlib
    from concurrent.futures import ThreadPoolExecutor, as_completed
    from pathlib import Path

    import marimo as mo
    import matplotlib.pyplot as plt
    import numpy as np
    import pandas as pd
    from scipy import stats

    # The module next to this notebook is found whatever starts the notebook.
    if str(Path(__file__).resolve().parent) not in sys.path:
        sys.path.insert(0, str(Path(__file__).resolve().parent))
    import lop_solver

    return (
        Path,
        ThreadPoolExecutor,
        as_completed,
        hashlib,
        itertools,
        json,
        lop_solver,
        mo,
        np,
        os,
        pd,
        plt,
        random,
        signal,
        stats,
        subprocess,
        threading,
        time,
        zlib,
    )


@app.cell(hide_code=True)
def _(mo):
    mo.md(r"""
    # LOP: benchmark of the stochastic local search algorithms

    Experiments of the implementation exercise 2 (INFO-H-413), comparing the
    **iterated local search (ILS)** and the **memetic algorithm** on the
    instances of size 150:

    1. termination criterion: average time of a full VND × 500 (cut-off factor);
    2. choice of the parameters with [irace](https://mlopez-ibanez.github.io/irace/)
       (needed to justify them in the report);
    3. one run per algorithm and instance, relative percentage deviation;
    4. correlation plot;
    5. statistical tests;
    6. qualified run-time distributions.

    Runs are executed in parallel, one solver process per thread. Finished runs
    are saved immediately, so an interrupted benchmark continues where it
    stopped. Only the short VND timing starts by itself: click on *Run the missing
    experiments* for the others. They are run again if the C code, the number of workers or their
    parameters change.
    """)
    return


@app.cell(hide_code=True)
def _(mo):
    code_guide = mo.md(r"""
    **How marimo works**

    - In the file, each cell is a function `_`. Its parameters are the variables that
      it reads from other cells, and `return` gives those that other cells can read.
      marimo writes both, so do not edit them by hand in the notebook.
    - The order of execution follows these variables, not the order in the file.
      When a value changes (a setting, for example), the cells that use it run again.
    - The last line of a cell is what it displays, like `fig_rtd` or
      `mo.vstack([...])`, which puts several elements under each other.
    - `mo.stop(condition, message)` stops the cell and shows the message. The cells that
      need its variables do not run either.

    **How the data flows**

    `make_job` describes a run → `run_stage` runs the missing ones in parallel and saves
    them → a cell turns the results into a table → tables and figures are saved in
    `OUTPUT_DIR`.

    A result is the dictionary of its job, plus its `trace`: the list of the
    improvements `[cost, CPU time]`, from the first to the last. So
    `result["trace"][-1][0]` is the final cost and `result["trace"][-1][1]` is the
    time when it was found.

    **Python syntax used often**

    | Syntax | Meaning | Example |
    |---|---|---|
    | `[f(x) for x in xs if test]` | List built by a loop, with an optional filter | `[2 * x for x in [1, 2, 3] if x > 1]` → `[4, 6]` |
    | `[... for a in A for b in B]` | Nested loops: `B` is the inner one | `[a + b for a in "xy" for b in "12"]` → `["x1", "x2", "y1", "y2"]` |
    | `{k: v for k, v in d.items()}` | The same for a dictionary | `{k: 2 * v for k, v in {"a": 1}.items()}` → `{"a": 2}` |
    | `[*a, *b]` | Puts the elements of `a` and `b` in one list | `[*[1, 2], *[3]]` → `[1, 2, 3]` |
    | `{**a, **b}` | Merges dictionaries, `b` wins if a key is in both | `{**{"x": 1}, **{"x": 2}}` → `{"x": 2}` |
    | `def f(*args, **labels)` | Accepts any number of values (tuple) and of named values (dictionary) | `make_job(..., algo="ILS")` → `labels = {"algo": "ILS"}` |
    | `a if test else b` | `a` if the test is true, otherwise `b` | `"quick" if IS_QUICK else "full"` |
    | `x or default` | `default` if `x` is empty, zero or `None` | `None or 500` → `500` |
    | `f"{x:.2f}"` | Text that contains a value, here with 2 decimals | `f"{3.14159:.2f} s"` → `"3.14 s"` |
    | `folder / "file"` | Joins paths (`pathlib`), it is not a division | `Path("data") / "input"` → `data/input` |
    | `with ... as x:` | Closes or stops `x` at the end of the block, even after an error | `with path.open("a") as file:` |
    """)
    mo.accordion({"How to read the code of this notebook": code_guide})
    return


@app.cell(hide_code=True)
def _(mo):
    mo.md("""
    ## Settings
    """)
    return


@app.cell(hide_code=True)
def _(Path, mo, os):
    def count_physical_cores() -> int:
        """Two threads of the same core slow each other down, so count cores.

        Linux gives, for each thread, the list of the threads of its core, for
        example "0-1" for the threads 0 and 1. {... for ...} without "key:" is a
        set, which ignores duplicates, so its size is the number of cores.
        """
        siblings = {
            path.read_text()
            for path in Path("/sys/devices/system/cpu").glob(
                "cpu[0-9]*/topology/thread_siblings_list"
            )
        }
        return len(siblings) or max(1, (os.cpu_count() or 2) // 2)

    # Options of the command line: "--workers 2" gives cli_args.get("workers") == 2,
    # and None if the option is absent. "or" then selects the default value.
    cli_args = mo.cli_args()
    is_script = mo.app_meta().mode == "script"
    n_cores = count_physical_cores()

    workers_ui = mo.ui.number(
        start=1,
        stop=os.cpu_count() or 1,
        value=int(cli_args.get("workers") or max(1, n_cores - 1)),
        label=f"Parallel runs ({n_cores} physical cores, keep one free)",
    )
    tuning_workers_ui = mo.ui.number(
        start=1,
        stop=os.cpu_count() or 1,
        value=int(cli_args.get("tuning-workers") or os.cpu_count() or 1),
        debounce=True,
        label="irace: parallel runs (its cut-off is extended to make up for the slowdown)",
    )
    quick_ui = mo.ui.checkbox(
        value="quick" in cli_args,
        label="Quick mode: only check that everything works, results are meaningless",
    )
    tuner_ui = mo.ui.dropdown(
        ["irace", "grid"],
        value=cli_args.get("tuner") or "irace",
        label="Choice of the parameters",
    )
    budget_ui = mo.ui.number(
        start=300,  # minimum of irace for these parameters
        stop=100_000,
        value=int(cli_args.get("tuning-budget") or 2000),
        label="irace: number of runs per algorithm",
    )
    factor_ui = mo.ui.number(
        start=1,
        stop=100_000,
        step=1,
        value=int(cli_args.get("time-factor") or 500),
        label="Cut-off factor: cut-off = VND time × factor (500 in the assignment)",
    )
    run_button = mo.ui.run_button(label="Run the missing experiments")
    mo.vstack(
        [
            workers_ui,
            factor_ui,
            tuner_ui,
            budget_ui,
            tuning_workers_ui,
            quick_ui,
            run_button,
        ]
    )
    return (
        budget_ui,
        factor_ui,
        is_script,
        quick_ui,
        run_button,
        tuner_ui,
        tuning_workers_ui,
        workers_ui,
    )


@app.cell
def _(budget_ui, factor_ui, quick_ui, tuner_ui, tuning_workers_ui, workers_ui):
    N_WORKERS = int(workers_ui.value)
    TUNING_WORKERS = int(tuning_workers_ui.value)  # only for irace
    IS_QUICK = quick_ui.value
    TUNER = tuner_ui.value

    # Values given by the assignment.
    ASSIGNMENT_TIME_FACTOR = 500
    RTD_TIME_FACTOR = 10  # RTD cut-off = cut-off * RTD_TIME_FACTOR
    RTD_REPETITIONS = 5 if IS_QUICK else 25
    RTD_N_INSTANCES = 2
    # Deviations (%) from the best known solution for the RTDs. A run stops when
    # it reaches the smallest one.
    RTD_TARGETS = [0.1, 0.25, 0.5, 1.0]

    # Choices made here.
    # cut-off = VND time * TIME_FACTOR, for the tuning and the final benchmark.
    TIME_FACTOR = 10 if IS_QUICK else int(factor_ui.value)
    VND_REPETITIONS = 10  # a VND is short, so its time is averaged
    N_TUNING_INSTANCES = 1 if IS_QUICK else 4  # only for the grid
    # The assignment does not limit the tuning, so its budget can be large.
    IRACE_BUDGET = 300 if IS_QUICK else int(budget_ui.value)
    ALPHA = 0.05

    ALGO_COLORS = {"ILS": "#257de0", "Memetic": "#f47230"}
    ALGO_STYLES = {"ILS": "-", "Memetic": "--"}
    return (
        ALGO_COLORS,
        ALGO_STYLES,
        ALPHA,
        ASSIGNMENT_TIME_FACTOR,
        IRACE_BUDGET,
        IS_QUICK,
        N_TUNING_INSTANCES,
        N_WORKERS,
        RTD_N_INSTANCES,
        RTD_REPETITIONS,
        RTD_TARGETS,
        RTD_TIME_FACTOR,
        TIME_FACTOR,
        TUNER,
        TUNING_WORKERS,
        VND_REPETITIONS,
    )


@app.cell(hide_code=True)
def _(IRACE_BUDGET, TUNER, TUNING_WORKERS, mo, tuning_cutoff):
    def irace_duration(n_runs):
        """Estimated duration of n_runs solver runs in irace, as a text.

        Each run lasts until the cut-off, and TUNING_WORKERS runs are done at a
        time.
        """
        minutes = n_runs * tuning_cutoff / TUNING_WORKERS / 60
        if minutes < 1:
            return "less than 1 min"
        # divmod gives the quotient and the remainder: 135 min -> 2 h and 15 min.
        hours, minutes = divmod(round(minutes), 60)
        return f"{hours} h {minutes:02d} min" if hours else f"{minutes} min"

    # One Markdown row per budget. A text multiplied by True is kept, and by False
    # is empty, so "**" (bold) is only written around the selected budget. The set
    # {...} avoids a duplicated row if this budget is already in the list.
    budget_rows = "\n".join(
        f"| {'**' * (n == IRACE_BUDGET)}{n}{'**' * (n == IRACE_BUDGET)} "
        f"| {irace_duration(n)} | {irace_duration(2 * n)} |"
        for n in sorted({500, 1000, 2000, 5000, IRACE_BUDGET})
    )
    irace_estimate = mo.md(
        f"**Estimated duration of irace: {irace_duration(2 * IRACE_BUDGET)}** "
        f"({TUNING_WORKERS} parallel runs of {tuning_cutoff:.2f} s, less if some runs are "
        "already saved)\n\n"
        "| Runs per algorithm | One algorithm | ILS and memetic |\n|---|---|---|\n"
        f"{budget_rows}"
    )
    irace_estimate if TUNER == "irace" else None
    return (irace_duration,)


@app.cell
def _(
    ASSIGNMENT_TIME_FACTOR,
    IS_QUICK,
    Path,
    TIME_FACTOR,
    TUNER,
    hashlib,
    subprocess,
):
    # parents[0] is the folder of this file (analysis/), parents[1] the one above.
    PROJECT_ROOT = Path(__file__).resolve().parents[1]
    INSTANCES_DIR = PROJECT_ROOT / "data" / "input" / "instances"
    BINARY = PROJECT_ROOT / "build" / "bin" / "lop"
    # Finished runs are shared by all the settings, but each way of choosing the
    # parameters and each cut-off factor has its own tables and figures.
    RUNS_DIR = (
        PROJECT_ROOT
        / "data"
        / "output"
        / ("analysis_quick" if IS_QUICK else "analysis")
    )
    # "OUTPUT_DIR /= x" is the same as "OUTPUT_DIR = OUTPUT_DIR / x": a subfolder.
    OUTPUT_DIR = RUNS_DIR
    if not IS_QUICK and TIME_FACTOR != ASSIGNMENT_TIME_FACTOR:
        OUTPUT_DIR /= f"factor_{TIME_FACTOR}"
    if TUNER == "irace":
        OUTPUT_DIR /= "irace"
    # The directories are only created when there is something to save, otherwise
    # each step of the cut-off factor in the settings would create one.

    # All the algorithms are in the same binary: same compiler, same flags.
    for command in (
        ["cmake", "-S", PROJECT_ROOT, "-B", PROJECT_ROOT / "build"],
        ["cmake", "--build", PROJECT_ROOT / "build", "--target", "lop"],
    ):
        subprocess.run(command, check=True, stdout=subprocess.DEVNULL)

    # Saved runs are only reused with the same code. A hash is a short fingerprint
    # of a content: any change in a source file gives another CODE_VERSION.
    code_hash = hashlib.sha1()
    for source in sorted([*PROJECT_ROOT.glob("src/*"), PROJECT_ROOT / "CMakeLists.txt"]):
        code_hash.update(source.read_bytes())
    CODE_VERSION = code_hash.hexdigest()

    # The order of the file defines "the first two instances". The last field of a
    # line is the cost. The others are joined, because one name of the file contains
    # a space by mistake ("N- be75eec_250").
    BEST_KNOWN = {}
    for line in (PROJECT_ROOT / "data/input/best_known.txt").read_text().splitlines():
        fields = line.split()
        if fields and "".join(fields[:-1]).endswith("_150"):
            BEST_KNOWN["".join(fields[:-1])] = int(fields[-1])
    INSTANCES = list(BEST_KNOWN)
    return (
        BEST_KNOWN,
        BINARY,
        CODE_VERSION,
        INSTANCES,
        INSTANCES_DIR,
        OUTPUT_DIR,
        PROJECT_ROOT,
        RUNS_DIR,
    )


@app.cell
def _(
    BEST_KNOWN,
    BINARY,
    CODE_VERSION,
    INSTANCES_DIR,
    N_WORKERS,
    RUNS_DIR,
    ThreadPoolExecutor,
    as_completed,
    hashlib,
    is_script,
    json,
    lop_solver,
    mo,
    random,
    run_button,
    zlib,
):
    def make_job(instance, args, time_limit=None, target=None, seed_id=None, **labels):
        """Describe one solver run, without starting it.

        The labels (algo, repetition...) are not given to the solver. They are
        copied in the result, to know later which run it was.
        """
        command = ["--instance", instance, "--result", *map(str, args)]
        if time_limit is not None:
            command += ["--time_limit", f"{time_limit:.4f}"]
        if target is not None:
            command += ["--target", str(target)]
        if seed_id is not None:
            # crc32 turns a text into a large number, always the same for the same
            # text. So each instance and repetition has its own reproducible seed,
            # shared by the two algorithms.
            seed = lop_solver.solver_seed(zlib.crc32(f"{instance}/{seed_id}".encode()))
            command += ["--seed", str(seed)]
        return {
            "instance": instance,
            "command": command,
            "time_limit": time_limit,
            **labels,
        }

    def job_key(job, repetition):
        """Fingerprint of everything that can change the result of a run.

        A saved run is reused if its key is the same. Otherwise, it is run again.
        """
        content = [CODE_VERSION, N_WORKERS, job["command"], repetition]
        return hashlib.sha1(json.dumps(content).encode()).hexdigest()

    def run_job(job):
        """Run the solver and return its improvements: [[cost, CPU time], ...]"""
        command = list(job["command"])
        # command is a copy, so the job keeps the short name of the instance. The key
        # is made from it, and must not depend on the location of the project.
        command[1] = str(INSTANCES_DIR / job["instance"])
        return lop_solver.run_solver(
            [str(BINARY), *command], timeout=300 + 20 * (job["time_limit"] or 0)
        )

    def run_stage(name, jobs, needs_button=True):
        """Run the jobs that are not saved yet, and return the results of all.

        In the interactive notebook, they wait for the button if needs_button.

        1. Read the saved runs, one JSON object per line: {"key": ..., "trace": ...}
        2. Find the jobs whose key is not saved, and wait for the button.
        3. Run them in parallel, and save each one as soon as it is finished.
        4. Return the jobs in their original order, with their trace.
        """
        path = RUNS_DIR / f"{name}_runs.jsonl"
        saved = {}
        if path.exists():
            for text in path.read_text().splitlines():
                # The last line is incomplete if the benchmark was killed.
                if text.endswith("}"):
                    entry = json.loads(text)
                    saved[entry["key"]] = entry["trace"]
            # Write the file again without this incomplete line.
            path.write_text(
                "".join(
                    json.dumps({"key": key, "trace": trace}) + "\n"
                    for key, trace in saved.items()
                )
            )

        keys = [job_key(job, job.get("repetition", 0)) for job in jobs]
        # zip goes through the two lists together: (keys[0], jobs[0]), ...
        missing = [(k, job) for k, job in zip(keys, jobs) if k not in saved]
        max_minutes = sum(job["time_limit"] or 0 for _, job in missing) / N_WORKERS / 60
        mo.stop(
            bool(missing)
            and needs_button
            and not is_script
            and not run_button.value,
            mo.callout(
                mo.md(
                    f"**{name}**: {len(missing)} runs missing, at most "
                    f"{max_minutes:.0f} min. Click on *Run the missing experiments*."
                ),
                kind="warn",
            ),
        )
        if missing:
            print(f"{name}: {len(missing)} runs, at most {max_minutes:.1f} min")

        # Random order, so that a slowdown of the computer does not affect only
        # one algorithm.
        random.Random(0).shuffle(missing)
        path.parent.mkdir(parents=True, exist_ok=True)
        # The executor keeps N_WORKERS threads. Each one starts a solver process, waits
        # for its end, then takes the next job. Threads are enough, although Python only
        # runs one at a time, because the computation is done in the solver processes.
        executor = ThreadPoolExecutor(max_workers=N_WORKERS)
        try:
            # submit returns at once, with a "future": the result of a job that is not
            # finished yet. The dictionary gives the key of the job of each future.
            futures = {executor.submit(run_job, job): k for k, job in missing}
            with path.open("a") as file:
                # as_completed gives each future when it finishes, whatever the order. Only
                # this loop writes in the file, so two threads never write at the same time.
                for future in mo.status.progress_bar(
                    as_completed(futures),
                    total=len(futures),
                    title=name,
                    remove_on_exit=True,
                ):
                    key = futures[future]
                    saved[key] = future.result()  # raises the error of the job, if any
                    file.write(json.dumps({"key": key, "trace": saved[key]}) + "\n")
                    file.flush()  # write now, so that nothing is lost if killed
        finally:
            # Also after an error or an interruption: do not start the waiting jobs.
            executor.shutdown(cancel_futures=True)

        return [{**job, "trace": saved[k]} for k, job in zip(keys, jobs)]

    def best_deviation(result):
        """Relative percentage deviation of the best solution found in time."""
        limit = result["time_limit"] or float("inf")
        cost = lop_solver.best_cost(result["trace"], limit)
        best_known = BEST_KNOWN[result["instance"]]
        return 100 * (best_known - cost) / best_known

    return best_deviation, make_job, run_stage


@app.cell(hide_code=True)
def _(mo):
    mo.md(r"""
    ## 1. Termination criterion

    A full VND (transpose → exchange → insert, first improvement, CW start) is
    run on each instance of size 150. The cut-off is the average time over all
    these instances, multiplied by the cut-off factor of the settings (500 in the
    assignment). All times are **CPU times**, and the VND
    is measured with the same number of parallel runs as the SLS algorithms.
    """)
    return


@app.cell
def _(INSTANCES, VND_REPETITIONS, make_job, run_stage):
    VND_ARGS = [
        *("--algo", "vnd", "--pivot", "first", "--sol_start", "c_and_w"),
        *("-n", "transpose", "-n", "exchange", "-n", "insert"),
    ]
    vnd_results = run_stage(
        "vnd",
        [
            make_job(instance, VND_ARGS, repetition=repetition)
            for instance in INSTANCES
            for repetition in range(VND_REPETITIONS)
        ],
        # Only a few seconds, and the cut-off and all the durations need it.
        needs_button=False,
    )
    return VND_ARGS, vnd_results


@app.cell
def _(
    ASSIGNMENT_TIME_FACTOR,
    RTD_TIME_FACTOR,
    TIME_FACTOR,
    best_deviation,
    mo,
    pd,
    vnd_results,
):
    # groupby + mean: one row per instance, with the average of its repetitions.
    # sort=False keeps the order of the instances.
    vnd_table = (
        pd.DataFrame(
            {
                "instance": result["instance"],
                "time_s": result["trace"][-1][1],
                "deviation_pct": best_deviation(result),
            }
            for result in vnd_results
        )
        .groupby("instance", sort=False)
        .mean()
    )
    # The VND is deterministic, so all its repetitions have the same cost.
    VND_COSTS = {result["instance"]: result["trace"][-1][0] for result in vnd_results}
    vnd_time = vnd_table["time_s"].mean()
    cutoff = round(vnd_time * TIME_FACTOR, 4)
    rtd_cutoff = cutoff * RTD_TIME_FACTOR
    factor_warning = mo.callout(
        mo.md(
            f"The cut-off factor is {TIME_FACTOR}, not {ASSIGNMENT_TIME_FACTOR} as "
            "asked by the assignment."
        ),
        kind="warn",
    )
    cutoff_table = mo.md(
        f"""
        | | |
        |---|---|
        | Average time of a VND | {vnd_time * 1000:.1f} ms |
        | **Cut-off (× {TIME_FACTOR})** | **{cutoff:.2f} s** |
        | Cut-off of the run-time distributions (× {RTD_TIME_FACTOR}) | {rtd_cutoff:.1f} s |
        """
    )
    mo.vstack(
        [cutoff_table]
        if TIME_FACTOR == ASSIGNMENT_TIME_FACTOR
        else [factor_warning, cutoff_table]
    )
    return VND_COSTS, cutoff, rtd_cutoff, vnd_table


@app.cell(hide_code=True)
def _(mo):
    mo.md(r"""
    ### Cut-off of irace

    irace can use more parallel runs than the final benchmark, but each run is
    then slower, as the threads share the cores, the cache and the memory. With the
    same cut-off, the parameters would be tuned for shorter searches. So the
    slowdown is measured, and the cut-off of irace is multiplied by it.

    The same ILS and memetic runs (same seed, so same work) are timed one at a
    time, while other runs keep the computer as busy as in the final benchmark,
    then as in irace. The slowdown is the ratio of the two times.
    """)
    return


@app.cell
def _(
    BINARY,
    CODE_VERSION,
    INSTANCES,
    INSTANCES_DIR,
    IS_QUICK,
    N_WORKERS,
    RUNS_DIR,
    ThreadPoolExecutor,
    hashlib,
    json,
    lop_solver,
    threading,
    time,
):
    # [::5] keeps one element out of 5: a sample of the instances.
    SLOWDOWN_INSTANCES = INSTANCES[:: 20 if IS_QUICK else 5]
    # Fixed work: these runs stop by themselves, and not after a given time.
    SLOWDOWN_CONFIGS = {
        "ILS": {"pivot": "best", "neighborhoods": "insert", "ils_n_try": 700},
        "Memetic": {
            "pivot": "best",
            "neighborhoods": "insert",
            "meme_pop": 20,
            "meme_mean_try": 5,
            "meme_divers_try": 1,
        },
    }
    WARM_UP_S = 3  # for the frequency of the CPU to settle

    def solver_command(algo, config, instance, *options):
        return [
            *(str(BINARY), "--instance", str(INSTANCES_DIR / instance), "--result"),
            *(*lop_solver.solver_args(algo, config, 0), *options),
        ]

    def time_under_load(n_parallel):
        """Mean CPU time of each algorithm when n_parallel runs are active.

        n_parallel - 1 threads run solvers in a loop, only to keep the computer
        busy. Meanwhile, this function runs the measured solvers one by one.
        """
        # A flag shared by the threads: set() tells all of them to stop.
        stop = threading.Event()

        def keep_busy(number):
            """Run ILS (even number) or memetic (odd number) until stop is set."""
            algo = list(SLOWDOWN_CONFIGS)[number % 2]
            # Without the "_try" options, the default values of lop_solver never stop the
            # algorithms, so each of these runs lasts exactly its time limit.
            config = {
                name: value
                for name, value in SLOWDOWN_CONFIGS[algo].items()
                if not name.endswith("_try")
            }
            instance = INSTANCES[number % len(INSTANCES)]
            command = solver_command(algo, config, instance, "--time_limit", "1")
            while not stop.is_set():
                lop_solver.run_solver(command, timeout=60)

        with ThreadPoolExecutor(max_workers=n_parallel) as executor:
            others = [executor.submit(keep_busy, i) for i in range(n_parallel - 1)]
            try:
                time.sleep(WARM_UP_S)
                # For each algorithm, the list of its times on the sample. [-1][1] is the
                # time of the last line of the solver, i.e. the duration of the run.
                times = {
                    algo: [
                        lop_solver.run_solver(
                            solver_command(algo, config, instance, "--seed", "1"),
                            timeout=60,
                            keep_end=True,
                        )[-1][1]
                        for instance in SLOWDOWN_INSTANCES
                    ]
                    for algo, config in SLOWDOWN_CONFIGS.items()
                }
            finally:
                # Without this, the threads would never stop after an error, and
                # the end of the "with" block would wait for them forever.
                stop.set()
            for other in others:
                other.result()  # raises the error, if any
        return {algo: sum(values) / len(values) for algo, values in times.items()}

    def measure_slowdown(n_parallel):
        """Slowdown of each algorithm, compared with N_WORKERS parallel runs.

        It is saved: the cut-off of an interrupted tuning must not change.
        """
        content = [CODE_VERSION, N_WORKERS, n_parallel]
        content += [SLOWDOWN_INSTANCES, SLOWDOWN_CONFIGS]
        key = hashlib.sha1(json.dumps(content).encode()).hexdigest()
        path = RUNS_DIR / "slowdown.json"
        saved = json.loads(path.read_text()) if path.exists() else {}
        if key not in saved:
            print(f"slowdown: {N_WORKERS} and {n_parallel} parallel runs, about 1 min")
            reference = time_under_load(N_WORKERS)
            loaded = time_under_load(n_parallel)
            saved[key] = {algo: loaded[algo] / reference[algo] for algo in loaded}
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(json.dumps(saved, indent=1))
        return saved[key]

    return (measure_slowdown,)


@app.cell
def _(N_WORKERS, TUNER, TUNING_WORKERS, cutoff, measure_slowdown, mo):
    # The grid uses the same number of parallel runs as the final benchmark.
    if TUNER == "irace" and TUNING_WORKERS != N_WORKERS:
        slowdowns = measure_slowdown(TUNING_WORKERS)
    else:
        slowdowns = {"ILS": 1.0, "Memetic": 1.0}
    # One cut-off for both algorithms, as in the final benchmark.
    slowdown = sum(slowdowns.values()) / len(slowdowns)
    tuning_cutoff = round(cutoff * slowdown, 4)
    speedup = TUNING_WORKERS / N_WORKERS / slowdown
    slowdown_table = mo.md(
        f"""
        | | |
        |---|---|
        | Parallel runs: final benchmark / irace | {N_WORKERS} / {TUNING_WORKERS} |
        | Slowdown of ILS / memetic | × {slowdowns["ILS"]:.2f} / × {slowdowns["Memetic"]:.2f} |
        | **Cut-off of irace** | {cutoff:.2f} s × {slowdown:.2f} = **{tuning_cutoff:.2f} s** |
        | Speed of the tuning, compared with {N_WORKERS} parallel runs | × {speedup:.2f} |
        """
    )
    slowdown_table if TUNER == "irace" else None
    return (tuning_cutoff,)


@app.cell(hide_code=True)
def _(mo):
    mo.md(r"""
    ## 2. Choice of the parameters

    Two methods are available, both with the same search effort per run as the
    final benchmark:

    - **irace** (default): iterated racing. It samples configurations, drops the
      bad ones as soon as a Friedman test shows that they are worse, and samples
      new ones around the best. It is run on **separate instances**: from each
      matrix of size 250, 150 random rows and the same columns are kept. They
      come from the same data as the instances of size 150, but none of these is
      used for the tuning.
    - **grid**: all the combinations of a small grid, on a few instances of the
      final benchmark (without the two of the run-time distributions). The
      combination with the lowest mean deviation is used.

    The ILS and memetic stopping rules (`ils_n_try`, `meme_divers_try`) are
    disabled, so that only the cut-off stops the algorithms.
    """)
    return


@app.cell
def _(itertools):
    NEIGHBORHOODS = ["exchange", "insert", "transpose+exchange+insert"]
    ILS_GRID = {
        "pivot": ["first", "best"],
        "neighborhoods": NEIGHBORHOODS,
        "ils_perturb_rate": [0.02, 0.05, 0.1, 0.2],
    }
    MEMETIC_GRID = {
        "pivot": ["first"],
        "neighborhoods": NEIGHBORHOODS,
        "meme_pop": [10, 25],
        "meme_cross_rate_mut": [0.0, 0.5, 0.8, 1.0],
    }

    def grid_configs(grid):
        """All the combinations of the values of a grid, as dictionaries.

        {"a": [1, 2], "b": [3]} -> [{"a": 1, "b": 3}, {"a": 2, "b": 3}]
        product gives the combinations of values, and zip puts the names back.
        """
        return [dict(zip(grid, values)) for values in itertools.product(*grid.values())]

    TUNING_CONFIGS = {
        "ILS": grid_configs(ILS_GRID),
        "Memetic": grid_configs(MEMETIC_GRID),
    }
    return (TUNING_CONFIGS,)


@app.cell
def _(
    INSTANCES,
    N_TUNING_INSTANCES,
    OUTPUT_DIR,
    RTD_N_INSTANCES,
    TUNING_CONFIGS,
    VND_COSTS,
    best_deviation,
    cutoff,
    lop_solver,
    make_job,
    np,
    pd,
    run_stage,
):
    def tune_with_grid():
        """Return the best configuration and the table of each algorithm."""
        candidates = INSTANCES[RTD_N_INSTANCES:]
        # Indices spread evenly over the candidates, rather than the first ones.
        instances = [
            candidates[i]
            for i in np.linspace(
                0, len(candidates), N_TUNING_INSTANCES, endpoint=False
            ).astype(int)
        ]
        results = run_stage(
            "tuning",
            [
                make_job(
                    instance,
                    lop_solver.solver_args(algo, config, VND_COSTS[instance]),
                    time_limit=cutoff,
                    seed_id="tuning",
                    algo=algo,
                    config_id=config_id,
                )
                for algo, configs in TUNING_CONFIGS.items()
                for config_id, config in enumerate(configs)
                for instance in instances
            ],
        )
        # Series indexed by (algo, config_id): mean_deviations["ILS"] contains the
        # mean deviation of each ILS configuration.
        mean_deviations = (
            pd.DataFrame(
                {
                    "algo": result["algo"],
                    "config_id": result["config_id"],
                    "deviation": best_deviation(result),
                }
                for result in results
            )
            .groupby(["algo", "config_id"])["deviation"]
            .mean()
        )
        OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
        best, tables = {}, {}
        for algo, configs in TUNING_CONFIGS.items():
            table = pd.DataFrame(configs)
            table["mean_deviation_pct"] = mean_deviations[algo]
            tables[algo] = table.sort_values("mean_deviation_pct")
            tables[algo].to_csv(OUTPUT_DIR / f"tuning_{algo.lower()}.csv", index=False)
            # idxmin: index (config_id) of the smallest value.
            best[algo] = configs[mean_deviations[algo].idxmin()]
        return best, tables, f"Grid, instances used: {', '.join(instances)}"

    return (tune_with_grid,)


@app.cell
def _(
    BINARY,
    CODE_VERSION,
    INSTANCES_DIR,
    IRACE_BUDGET,
    IS_QUICK,
    OUTPUT_DIR,
    PROJECT_ROOT,
    RUNS_DIR,
    TUNING_WORKERS,
    VND_ARGS,
    hashlib,
    irace_duration,
    is_script,
    json,
    lop_solver,
    mo,
    np,
    os,
    pd,
    run_button,
    signal,
    subprocess,
    tuning_cutoff,
):
    IRACE_DIR = PROJECT_ROOT / "analysis" / "irace"
    # Everything in the build directory is generated again when it is missing.
    IRACE_BUILD_DIR = (
        PROJECT_ROOT / "build" / ("irace_quick" if IS_QUICK else "irace")
    )
    IRACE_ALGOS = ["ILS", "Memetic"]

    def make_training_instances():
        """Cut an instance of size 150 out of each instance of size 250."""
        directory = IRACE_BUILD_DIR / "instances"
        directory.mkdir(parents=True, exist_ok=True)
        rng = np.random.default_rng(0)
        paths = []
        for source_path in sorted(INSTANCES_DIR.glob("*_250")):
            # The first number goes in size, and all the others in the list cells.
            size, *cells = map(int, source_path.read_text().split())
            matrix = np.array(cells).reshape(size, size)
            kept = np.sort(rng.choice(size, 150, replace=False))
            path = directory / f"{source_path.name}_cut150"
            # Same format as the other instances: the first line is a comment.
            # np.ix_ selects the crossing of these rows and columns: a 150 x 150 matrix.
            rows = (" ".join(map(str, row)) for row in matrix[np.ix_(kept, kept)])
            path.write_text("\n150\n" + "\n".join(rows) + "\n")
            paths.append(path)
        return paths

    def run_irace(algo, context, paths, key):
        """Run irace on one algorithm. Finished solver runs are not run again."""
        name = algo.lower()
        directory = IRACE_BUILD_DIR / name
        directory.mkdir(parents=True, exist_ok=True)
        (directory / "context.json").write_text(json.dumps({**context, "algo": algo}))
        (directory / "instances.txt").write_text("\n".join(map(str, paths)) + "\n")
        elites_path = directory / "elites.csv"
        elites_path.unlink(missing_ok=True)
        log_path = OUTPUT_DIR / f"irace_{name}.txt"

        with log_path.open("w") as log_file:
            # In its own session, so that an interruption also stops the solvers.
            process = subprocess.Popen(
                [
                    *("Rscript", IRACE_DIR / "tune.R"),
                    IRACE_DIR / f"parameters-{name}.txt",
                    directory / "instances.txt",
                    OUTPUT_DIR / f"irace_{name}.Rdata",
                    elites_path,
                    *(str(IRACE_BUDGET), str(TUNING_WORKERS)),
                ],
                cwd=directory,
                stdout=log_file,
                stderr=subprocess.STDOUT,
                start_new_session=True,
            )
            # If the notebook is interrupted during wait(), finally is still executed.
            # poll() is None while irace is running. killpg stops its whole process group:
            # irace, its R processes and the solvers.
            try:
                process.wait()
            finally:
                if process.poll() is None:
                    os.killpg(process.pid, signal.SIGKILL)
                    process.wait()
        if process.returncode != 0 or not elites_path.exists():
            raise RuntimeError(
                f"irace failed, see {log_path}:\n{log_path.read_text()[-2000:]}"
            )
        table = pd.read_csv(elites_path)
        table.to_csv(OUTPUT_DIR / f"tuning_{name}.csv", index=False)
        (OUTPUT_DIR / f"irace_{name}_key.txt").write_text(key)

    def tune_with_irace():
        """Return the best configuration and the elites of each algorithm.

        irace runs target-runner, a separate program that cannot read the variables
        of this notebook. What it needs is written in context.json by run_irace.

        There are two levels of saving. If the key of an algorithm did not change,
        its tuning is finished and irace is not started. Otherwise irace starts, but
        target-runner reuses the runs saved in irace_runs.jsonl.
        """
        paths = make_training_instances()
        version = hashlib.sha1(json.dumps([CODE_VERSION, TUNING_WORKERS]).encode())
        for path in paths:
            version.update(path.read_bytes())
        context = {
            "binary": str(BINARY),
            "notebook_pid": os.getpid(),
            "runs": str(RUNS_DIR / "irace_runs.jsonl"),
            "time_limit": tuning_cutoff,
            "version": version.hexdigest(),
            "vnd_costs": {
                path.name: lop_solver.run_solver(
                    [str(BINARY), "--instance", str(path), "--result", *VND_ARGS],
                    timeout=60,
                )[-1][0]
                for path in paths
            },
        }

        keys = {}
        for algo in IRACE_ALGOS:
            key_hash = hashlib.sha1(
                json.dumps([context["version"], tuning_cutoff, IRACE_BUDGET]).encode()
            )
            for used_path in (
                IRACE_DIR / f"parameters-{algo.lower()}.txt",
                IRACE_DIR / "scenario.txt",
                IRACE_DIR / "tune.R",
                IRACE_DIR / "target-runner",
                PROJECT_ROOT / "analysis" / "lop_solver.py",
            ):
                key_hash.update(used_path.read_bytes())
            keys[algo] = key_hash.hexdigest()

        def is_saved(algo):
            path = OUTPUT_DIR / f"irace_{algo.lower()}_key.txt"
            return path.exists() and path.read_text() == keys[algo]

        missing = [algo for algo in IRACE_ALGOS if not is_saved(algo)]
        duration = irace_duration(len(missing) * IRACE_BUDGET)
        mo.stop(
            bool(missing) and not is_script and not run_button.value,
            mo.callout(
                mo.md(
                    f"**irace** ({', '.join(missing)}): about {duration}, "
                    "less if some runs are saved. Click on *Run the missing "
                    "experiments*."
                ),
                kind="warn",
            ),
        )
        if missing:
            print(f"irace: {', '.join(missing)}, about {duration}")
            has_irace = 'quit(status = !requireNamespace("irace", quietly = TRUE))'
            if subprocess.run(["Rscript", "-e", has_irace]).returncode != 0:
                raise RuntimeError("The R package irace is missing, see README.md")
        OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
        for algo in missing:
            with mo.status.spinner(
                title=f"irace: {algo}",
                subtitle=f"Progress in {OUTPUT_DIR / f'irace_{algo.lower()}.txt'}",
                remove_on_exit=True,
            ):
                run_irace(algo, context, paths, keys[algo])

        best, tables = {}, {}
        for algo in IRACE_ALGOS:
            tables[algo] = pd.read_csv(OUTPUT_DIR / f"tuning_{algo.lower()}.csv")
            # The first elite is the best one. Inactive parameters are empty (NaN),
            # so notna removes them. item() converts a numpy number to a Python one.
            parameters = tables[algo].drop(
                columns=["irace_id", "n_runs", "mean_vs_vnd_pct"]
            )
            best[algo] = {
                parameter: values.iloc[0].item()
                if hasattr(values.iloc[0], "item")
                else values.iloc[0]
                for parameter, values in parameters.items()
                if pd.notna(values.iloc[0])
            }
        return (
            best,
            tables,
            f"irace, {IRACE_BUDGET} runs per algorithm on {len(paths)} separate "
            "instances. `mean_vs_vnd_pct` is the mean deviation from the cost of a "
            "VND: negative is better.",
        )

    return (tune_with_irace,)


@app.cell
def _(TUNER, mo, tune_with_grid, tune_with_irace):
    best_configs, tuning_tables, tuning_description = (
        tune_with_irace() if TUNER == "irace" else tune_with_grid()
    )
    mo.vstack(
        [
            mo.md(tuning_description),
            # The * adds the block of each algorithm directly in the outer list.
            *(
                mo.vstack(
                    [
                        mo.md(f"**{name}**, best: `{best_configs[name]}`"),
                        mo.ui.table(table.round(4), selection=None),
                    ]
                )
                for name, table in tuning_tables.items()
            ),
        ]
    )
    return (best_configs,)


@app.cell(hide_code=True)
def _(mo):
    mo.md(r"""
    ## 3. Relative percentage deviation

    Each algorithm is run once on each instance of size 150, until the cut-off.

    $$\Delta = 100 \cdot \frac{\text{best known} - \text{cost}}{\text{best known}}$$

    Lower is better, and 0 means that the best known solution was reached.
    """)
    return


@app.cell
def _(
    INSTANCES,
    VND_COSTS,
    best_configs,
    cutoff,
    lop_solver,
    make_job,
    run_stage,
):
    main_results = run_stage(
        "main",
        [
            make_job(
                instance,
                lop_solver.solver_args(algo, config, VND_COSTS[instance]),
                time_limit=cutoff,
                seed_id="main",
                algo=algo,
            )
            for instance in INSTANCES
            for algo, config in best_configs.items()
        ],
    )
    return (main_results,)


@app.cell
def _(OUTPUT_DIR, best_deviation, main_results, mo, pd, vnd_table):
    # pivot: from one row per run to one row per instance and one column per algorithm.
    deviations = pd.DataFrame(
        {
            "instance": result["instance"],
            "algo": result["algo"],
            "deviation": best_deviation(result),
        }
        for result in main_results
    ).pivot(index="instance", columns="algo", values="deviation")
    vnd_table.to_csv(OUTPUT_DIR / "vnd.csv")
    deviations.to_csv(OUTPUT_DIR / "deviations.csv")

    # axis=1 puts the columns side by side. agg computes each statistic per column.
    summary = pd.concat(
        [vnd_table["deviation_pct"].rename("VND (reference)"), deviations], axis=1
    ).agg(["mean", "std", "median", "min", "max"])
    # .T swaps rows and columns: one row per algorithm.
    summary.T.to_csv(OUTPUT_DIR / "deviations_summary.csv")

    mo.vstack(
        [
            mo.md("**Deviation (%) over all the instances**"),
            summary.T.round(4),
            mo.md("**Deviation (%) per instance**"),
            mo.ui.table(deviations.round(4).reset_index(), selection=None),
        ]
    )
    return (deviations,)


@app.cell(hide_code=True)
def _(mo):
    mo.md(r"""
    ## 4. Correlation plot

    Each point is an instance. Below the diagonal, the memetic algorithm is better;
    above, the ILS is better.
    """)
    return


@app.cell
def _(OUTPUT_DIR, deviations, plt, stats):
    pearson = stats.pearsonr(deviations["ILS"], deviations["Memetic"])
    spearman = stats.spearmanr(deviations["ILS"], deviations["Memetic"])

    fig_correlation, ax_correlation = plt.subplots(
        figsize=(5.5, 5.5), constrained_layout=True
    )
    # The first min() gives one value per algorithm, the second the smallest of them.
    # "or 1" avoids an axis of length 0 if all the deviations are 0.
    axis_min = min(0, deviations.min().min())
    axis_max = deviations.max().max() * 1.08 or 1
    ax_correlation.plot(
        [axis_min, axis_max], [axis_min, axis_max], color="#9c9c9c", lw=1, zorder=1
    )
    ax_correlation.scatter(
        deviations["ILS"],
        deviations["Memetic"],
        s=48,
        color="#257de0",
        edgecolor="white",
        linewidth=1,
        zorder=2,
    )
    ax_correlation.set(
        xlim=(axis_min, axis_max),
        ylim=(axis_min, axis_max),
        aspect="equal",
        xlabel="ILS: deviation from best known (%)",
        ylabel="Memetic: deviation from best known (%)",
        title=f"Pearson r = {pearson.statistic:.2f} (p = {pearson.pvalue:.2g}), "
        f"Spearman ρ = {spearman.statistic:.2f} (p = {spearman.pvalue:.2g})",
    )
    ax_correlation.title.set_fontsize(10)
    ax_correlation.grid(color="#e6e6e6", lw=0.6)
    ax_correlation.set_axisbelow(True)
    ax_correlation.spines[["top", "right"]].set_visible(False)
    fig_correlation.savefig(OUTPUT_DIR / "correlation.svg")
    fig_correlation
    return


@app.cell(hide_code=True)
def _(mo):
    mo.md(r"""
    ## 5. Statistical tests

    Paired tests on the deviations of the two algorithms, as each instance is
    solved by both. The null hypothesis is that there is no difference. The
    Wilcoxon signed-rank test does not assume that the differences are normally
    distributed, so it is the one used for the conclusion. The Shapiro-Wilk test
    checks this assumption for the t-test.
    """)
    return


@app.cell
def _(ALPHA, OUTPUT_DIR, deviations, mo, pd, stats):
    # One value per instance. Positive: the memetic algorithm is better.
    difference = deviations["ILS"] - deviations["Memetic"]
    wilcoxon = stats.wilcoxon(deviations["ILS"], deviations["Memetic"])
    ttest = stats.ttest_rel(deviations["ILS"], deviations["Memetic"])
    shapiro = stats.shapiro(difference)

    tests = pd.DataFrame(
        [
            ("Wilcoxon signed-rank", wilcoxon.statistic, wilcoxon.pvalue),
            ("Paired Student t-test", ttest.statistic, ttest.pvalue),
            ("Shapiro-Wilk on the differences", shapiro.statistic, shapiro.pvalue),
        ],
        columns=["test", "statistic", "p_value"],
    )
    tests.to_csv(OUTPUT_DIR / "tests.csv", index=False)

    if wilcoxon.pvalue < ALPHA:
        lower = "Memetic" if difference.median() > 0 else "ILS"
        conclusion = (
            f"The difference is **significant** at α = {ALPHA}. "
            f"{lower} has the lower deviation on most instances."
        )
    else:
        conclusion = f"The difference is **not significant** at α = {ALPHA}."

    mo.vstack(
        [
            tests,
            mo.md(
                f"""
                {conclusion}

                ILS is better on {(difference < 0).sum()} instances, memetic on
                {(difference > 0).sum()}, equal on {(difference == 0).sum()}.
                Mean difference (ILS − memetic): {difference.mean():.4f} points.
                """
            ),
        ]
    )
    return


@app.cell(hide_code=True)
def _(mo):
    mo.md(r"""
    ## 6. Qualified run-time distributions

    On the first two instances, each algorithm is repeated with different random
    seeds, until it reaches the smallest target deviation or 10 times the cut-off.
    The curves show the share of the repetitions that reached the target within a
    given CPU time. A curve that ends below 1 means that some repetitions failed.
    """)
    return


@app.cell
def _(
    BEST_KNOWN,
    INSTANCES,
    RTD_N_INSTANCES,
    RTD_REPETITIONS,
    RTD_TARGETS,
    VND_COSTS,
    best_configs,
    lop_solver,
    make_job,
    np,
    rtd_cutoff,
    run_stage,
):
    def target_cost(instance, deviation):
        """Smallest cost that is within the deviation (%) of the best known."""
        return int(np.ceil(BEST_KNOWN[instance] * (1 - deviation / 100)))

    rtd_instances = INSTANCES[:RTD_N_INSTANCES]
    rtd_results = run_stage(
        "rtd",
        # One run is enough for all the targets: it stops at the hardest one, and its
        # trace contains the time when it reached the easier ones.
        [
            make_job(
                instance,
                lop_solver.solver_args(algo, config, VND_COSTS[instance]),
                time_limit=rtd_cutoff,
                target=target_cost(instance, min(RTD_TARGETS)),
                seed_id=f"rtd-{repetition}",
                algo=algo,
                repetition=repetition,
            )
            for instance in rtd_instances
            for algo, config in best_configs.items()
            for repetition in range(RTD_REPETITIONS)
        ],
    )
    return rtd_instances, rtd_results, target_cost


@app.cell
def _(
    OUTPUT_DIR,
    RTD_TARGETS,
    mo,
    np,
    pd,
    rtd_cutoff,
    rtd_results,
    target_cost,
):
    def time_to_target(result, deviation):
        """CPU time to reach the target, infinite if it was not reached."""
        goal = target_cost(result["instance"], deviation)
        # The costs of the trace only increase, so the first one is the earliest.
        times = [time for cost, time in result["trace"] if cost >= goal]
        return times[0] if times and times[0] <= rtd_cutoff else np.inf

    rtd_times = pd.DataFrame(
        {
            "instance": result["instance"],
            "algo": result["algo"],
            "repetition": result["repetition"],
            "target_pct": deviation,
            "time_s": time_to_target(result, deviation),
        }
        for result in rtd_results
        for deviation in RTD_TARGETS
    )
    rtd_times.to_csv(OUTPUT_DIR / "rtd_times.csv", index=False)

    rtd_summary = (
        rtd_times.groupby(["instance", "target_pct", "algo"], sort=False)["time_s"]
        # name=function creates a column with this name. A lambda is a function without
        # name: here, it receives the times of all the repetitions of a group. The mean
        # of True (1) and False (0) values is the share of True.
        .agg(
            success_rate=lambda times: np.isfinite(times).mean(),
            # infinite if less than half of the repetitions reached the target.
            median_time_s=lambda times: np.sort(times)[(len(times) - 1) // 2],
        )
        .reset_index()
        .sort_values(["instance", "target_pct", "algo"])
    )
    rtd_summary.to_csv(OUTPUT_DIR / "rtd_summary.csv", index=False)
    mo.ui.table(rtd_summary.round(3), selection=None, page_size=20)
    return (rtd_times,)


@app.cell
def _(
    ALGO_COLORS,
    ALGO_STYLES,
    OUTPUT_DIR,
    RTD_TARGETS,
    np,
    plt,
    rtd_cutoff,
    rtd_instances,
    rtd_times,
):
    # One row per target, one column per instance. squeeze=False: axes_rtd always has
    # two dimensions, even with a single instance.
    fig_rtd, axes_rtd = plt.subplots(
        len(RTD_TARGETS),
        len(rtd_instances),
        figsize=(9, 2.3 * len(RTD_TARGETS)),
        sharex=True,
        sharey=True,
        squeeze=False,
        constrained_layout=True,
    )
    reached_times = rtd_times.loc[np.isfinite(rtd_times["time_s"]), "time_s"]
    time_min = min(reached_times.min(), rtd_cutoff / 10) * 0.8
    for row, deviation_pct in enumerate(RTD_TARGETS):
        for column, rtd_instance in enumerate(rtd_instances):
            ax = axes_rtd[row, column]
            for algo_name, color in ALGO_COLORS.items():
                # A condition on a column gives one True or False per row. & means "and".
                selected = rtd_times[
                    (rtd_times["instance"] == rtd_instance)
                    & (rtd_times["target_pct"] == deviation_pct)
                    & (rtd_times["algo"] == algo_name)
                ]["time_s"]
                # Empirical distribution: after the i-th fastest success, i runs out of all of
                # them have reached the target. The failed runs count in the total, so the curve
                # stays below 1. Example: times 1, 2 and inf -> 1/3 at 1 s, 2/3 at 2 s.
                reached = np.sort(selected[np.isfinite(selected)])
                share = np.arange(1, len(reached) + 1) / len(selected)
                # Points added at both ends, to draw from 0 and up to the cut-off. "post": the
                # curve stays flat, then jumps at each success.
                ax.step(
                    [time_min, *reached, rtd_cutoff],
                    [0, *share, share[-1] if len(share) else 0],
                    where="post",
                    color=color,
                    ls=ALGO_STYLES[algo_name],
                    lw=2,
                    label=algo_name,
                )
            ax.set(
                xscale="log",
                xlim=(time_min, rtd_cutoff),
                ylim=(-0.03, 1.05),
                title=f"{rtd_instance}, within {deviation_pct}% of best known",
            )
            ax.title.set_fontsize(10)
            ax.grid(color="#e6e6e6", lw=0.6)
            ax.set_axisbelow(True)
            ax.spines[["top", "right"]].set_visible(False)
    fig_rtd.supxlabel("CPU time (s, log scale)", fontsize=10)
    fig_rtd.supylabel("Share of the runs that reached the target", fontsize=10)
    fig_rtd.legend(
        *axes_rtd[0, 0].get_legend_handles_labels(),
        loc="outside upper center",
        ncols=2,
        frameon=False,
    )
    fig_rtd.savefig(OUTPUT_DIR / "rtd.svg")
    fig_rtd
    return


@app.cell(hide_code=True)
def _(OUTPUT_DIR, mo):
    mo.md(f"""
    Tables (CSV) and figures (SVG) are saved in `{OUTPUT_DIR}`.
    """)
    return


if __name__ == "__main__":
    app.run()
