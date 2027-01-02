# crbcc 0.3.0

* The bytecode is again the same as that of the 'compiler' package on
  R-devel (R 4.7.0), which changed how it compiles a numeric `switch()`
  with empty alternatives, the value of a complex assignment in a loop,
  and `return()` in `compile()` (#47). The error for a call to the empty
  symbol has the new field `name` of R-devel. On R 4.5 and R 4.6, crbcc
  compiles as before.

* Faster compilation:
  - constant folding of arithmetic on scalars skips `tryCatch()` when
    the operation cannot signal a condition;
  - the compiler allocates its working memory from an arena;
  - variable lookups, inline handlers and the constant pool do less
    work.

* Fixed PROTECT errors that rchk found.

* The native routines are registered with `R_forceSymbols()`.

* The tests on CRAN compile only the closures of 'base' and 'compiler'.
  With `NOT_CRAN=true`, they compile all base and recommended packages.

# crbcc 0.2.0

This version was released only on GitHub, not on CRAN.

* `cmpfun()` takes the arguments of `compiler::cmpfun()`: `f` (it was
  `fun`) and `options = NULL`. It reads options as `compiler::cmpfun()`
  does, and returns a builtin or special function unchanged.

* The bytecode is the same as that of the 'compiler' package for all
  closures of the base and recommended packages. crbcc also gives the
  same errors, warnings and notes as GNU R.

* `cmpfile()` supports `verbose = TRUE`.

* New `enable_r_cmd_install_hook()` and `r_cmd_install_hook_path()`, to
  compile the packages that `R CMD INSTALL` installs with crbcc.

* New vignette and pkgdown site, with benchmarks of crbcc against the
  'compiler' package.

* Faster compilation, with a hash table for the constant pool.

# crbcc 0.1.0

* First release on CRAN.
