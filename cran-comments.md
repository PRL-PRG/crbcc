## Submission

This version fixes the errors and the NOTE of the CRAN checks of crbcc 0.1.0,
which are to be fixed before 2027-01-17:

* ERROR in the tests on r-devel (Debian gcc, Fedora clang and gcc, M1mac):
  crbcc must give the same bytecode as the 'compiler' package, and R-devel
  changed the compiler (r90808, r90969, r91159) and added the field 'name'
  to the condition of a missing argument. crbcc now follows these
  changes on R >= 4.7.0, and compiles as before on R 4.5 and R 4.6.
* NOTE "Please ensure forceSymbols = TRUE": the native routines are now
  registered with R_forceSymbols().

Version 0.2.0 was released on GitHub only, thus the version goes from 0.1.0
to 0.3.0.

## Test environments

* Ubuntu 24.04 (Docker), R 4.6.1
* Ubuntu (R-hub container ubuntu-gcc16), R-devel r91164
* GitHub Actions: ubuntu-latest and macos-latest, R release
* win-builder: R-devel (TODO: result)

## R CMD check results

0 errors | 0 warnings | 0 notes

## Reverse dependencies

There are no reverse dependencies.
