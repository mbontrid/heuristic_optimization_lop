"""Command line and output of the solver.

Shared by the notebook analysis.py and by irace/target-runner, so that the
tuning and the final benchmark run the algorithms in exactly the same way. Only
the standard library is used: target-runner is started once per run.
"""

import re
import subprocess
import threading

RESULT_PATTERN = re.compile(r"RESULT cost=(\d+) time=([0-9.eE+-]+)")

# Disables the stopping rules of the algorithms: only the time limit stops them.
NEVER = 10**9

# Values used when they are not given by the configuration.
FIXED_ARGS = {
    "ILS": {
        "algo": "ils",
        "sol_start": "c_and_w",
        "ils_worst": 0,
        "ils_n_try": NEVER,
    },
    "Memetic": {
        "algo": "memetic",
        "sol_start": "random",
        "meme_offspring": 11,
        "meme_mut_rate": 0.1,
        "meme_cross_rate": 0.5,
        "meme_mean_try": 30,
        "meme_divers_try": NEVER,
    },
}


def solver_args(algo, config, vnd_cost):
    """Command line of an algorithm with the given parameters.

    The names are those of the solver options, except:
    - neighborhoods: neighborhoods of the VND in order, separated by "+";
    - ils_acceptance: "better" or "worse", only there to make ils_worst_pct
      optional in irace;
    - ils_worst_pct: ils_worst in % of vnd_cost, the cost found by a VND on the
      instance. An absolute value would not suit all the instances, as their
      costs go from 10^5 to 10^7.
    """
    values = {**FIXED_ARGS[algo], **config}
    values.pop("ils_acceptance", None)
    if "ils_worst_pct" in values:
        worst_pct = float(values.pop("ils_worst_pct"))
        values["ils_worst"] = round(vnd_cost * worst_pct / 100)

    args = []
    for name, value in values.items():
        if name == "neighborhoods":
            for neighborhood in value.split("+"):
                args += ["--neighborhood", neighborhood]
        else:
            args += [f"--{name}", str(value)]
    return args


def solver_seed(number):
    """Convert any non negative integer to a seed accepted by the solver."""
    return number % 2147483645 + 1


def run_solver(command, timeout, keep_end=False):
    """Run the solver and return its improvements: [[cost, CPU time], ...]

    The output is read line by line: an ILS that accepts worse solutions prints
    thousands of them per second. Only the improvements of the best cost are kept.
    With keep_end, the last line is also kept, to know when the solver stopped.
    """
    process = subprocess.Popen(
        command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True
    )
    # The solver stops by itself. The timeout only detects a problem.
    watchdog = threading.Timer(timeout, process.kill)
    watchdog.start()
    trace = []
    match = None
    try:
        with process:
            for line in process.stdout:
                match = RESULT_PATTERN.match(line)
                if match and (not trace or int(match[1]) > trace[-1][0]):
                    trace.append([int(match[1]), float(match[2])])
            if match and keep_end:
                trace.append([int(match[1]), float(match[2])])
            errors = process.stderr.read()
    finally:
        watchdog.cancel()
    if process.returncode != 0 or errors or not trace:
        raise RuntimeError(f"Solver failed: {command}\n{errors}")
    return trace


def best_cost(trace, time_limit):
    """Cost of the best solution found within the time limit."""
    costs = [cost for cost, time in trace if time <= time_limit]
    # The first solution is kept if even this one came too late.
    return max(costs, default=trace[0][0])
