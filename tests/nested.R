## A compile in a calling handler of a compile must not change the arena of
## the outer compile, also if it stops with an error. The assignment to
## c("a", "b") gives a warning, and the compile of bad stops with an error.
## With an arena in a global variable, this test stopped R with a segfault
## only in a new R session. Thus this test is in a separate file.
f <- function() NULL
body(f) <- bquote({ .(as.call(list(as.name("<-"), c("a", "b"), 1))); x })
bad <- function() NULL
body(bad) <- as.call(list(quote(expr = )))
err <- NULL
## A full gctorture takes minutes, too long for CRAN. It runs only with
## NOT_CRAN=true; on CRAN a GC every 100 allocations.
if (identical(Sys.getenv("NOT_CRAN"), "true")) gctorture(TRUE) else gctorture2(100)
code <- withCallingHandlers(crbcc::cmpfun(f), warning = function(w) {
  err <<- try(crbcc::cmpfun(bad), silent = TRUE)
  invokeRestart("muffleWarning")
})
gctorture(FALSE)
expected <- suppressWarnings(compiler::cmpfun(f))
stopifnot(inherits(err, "try-error"), crbcc:::identical_strict(expected, code))
