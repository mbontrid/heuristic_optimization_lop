# Tune one algorithm with irace. Started by the notebook assignment2.py:
#   Rscript tune.R <parameters> <instances list> <log file> <elites csv> <budget> <parallel>
# It is run in the directory that contains the context.json of target-runner.
library(irace)

args <- commandArgs(trailingOnly = TRUE)
script <- sub("^--file=", "", grep("^--file=", commandArgs(), value = TRUE))
irace_dir <- dirname(normalizePath(script))

scenario <- readScenario(
  filename = file.path(irace_dir, "scenario.txt"),
  scenario = list(
    targetRunner = file.path(irace_dir, "target-runner"),
    parameterFile = args[1],
    trainInstancesDir = "",
    trainInstancesFile = args[2],
    logFile = args[3],
    maxExperiments = as.integer(args[5]),
    parallel = as.integer(args[6]),
    execDir = getwd()
  )
)
elites <- irace_main(scenario)

# Elite configurations with their mean result. irace_main returns the best one
# first, whereas getFinalElites sorts them by ID.
results <- read_logfile(args[3])
costs <- results$experiments[, as.character(elites$.ID.), drop = FALSE]
elites <- cbind(
  removeConfigurationsMetaData(elites),
  irace_id = elites$.ID.,
  n_runs = colSums(!is.na(costs)),
  mean_vs_vnd_pct = colMeans(costs, na.rm = TRUE)
)
write.csv(elites, args[4], row.names = FALSE, na = "")
