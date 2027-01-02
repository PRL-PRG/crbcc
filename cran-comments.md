## Submission

This version fixes the check ERRORs on r-devel and the forceSymbols NOTE
of crbcc 0.1.0, to be fixed before 2027-01-17. crbcc must give the same
bytecode as the 'compiler' package, and R-devel changed the compiler; crbcc
now follows these changes on R >= 4.7.0.

## Changes since 0.1.0

Version 0.2.0 was released on GitHub only, thus this version also has the
changes of 0.2.0 (see NEWS.md):

* cmpfun() takes the arguments of compiler::cmpfun(): 'f' (it was 'fun')
  and options = NULL.
* The bytecode, errors, warnings and notes are the same as those of the
  'compiler' package for all closures of the base and recommended packages.
* New enable_r_cmd_install_hook() and r_cmd_install_hook_path(), to compile
  the packages that R CMD INSTALL installs with crbcc. The hook is enabled
  only when the user calls enable_r_cmd_install_hook().
* A vignette, and faster compilation.

## Reverse dependencies

There are no reverse dependencies.
