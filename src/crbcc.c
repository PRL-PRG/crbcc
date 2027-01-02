#pragma region Headers

#ifndef R_NO_REMAP
#define R_NO_REMAP
#endif

#include <R.h>
#include <Rinternals.h>
#include <Rversion.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>

#include "hash.h"

// The compiler of R 4.7.0 differs from that of R 4.6 in three places (see
// RDEVEL_COMPILER below). crbcc has to give the bytecode of the compiler of
// the R it is built for.
// NOTE: once 4.7.0 becomes stable, bump R version dependency and remove this 
#if R_VERSION >= R_Version(4, 7, 0)
#define RDEVEL_COMPILER 1
#else
#define RDEVEL_COMPILER 0
#endif

#define END_OPCODES -1

static SEXP R_TrueValue;
static SEXP R_FalseValue;
static int BCVersion;

// R_init_crbcc() installs these symbols once
static SEXP ExpressionSymbol;         // "expression"
static SEXP InternalSymbol;           // ".Internal"
static SEXP IsBuiltinInternalSymbol;  // "is.builtin.internal"
static SEXP LocalSymbol;              // "local"
static SEXP MkCodeSymbol;             // "mkCode"
static SEXP SrcrefSymbol;             // "srcref"
static SEXP TmpSymbol;                // "*tmp*"
static SEXP ValueSymbol;              // "value"
static SEXP VtmpSymbol;               // "*vtmp*"

#define SEQ_ALONG(iter_name, along_var) for (SEXP iter_name = along_var; iter_name != R_NilValue; iter_name = CDR(iter_name))
#define SEQ_ALONG_IX(iter_name, along_var, iter) \
  int iter = 0; \
  for (SEXP iter_name = along_var; iter_name != R_NilValue; iter_name = CDR(iter_name), iter++)

// assuming "cb" varibale is a code buffer pointer
// in relevant context
#define PUTCONST(const) cb_putconst(cb, const)
#define L(x) (-(x + 1)) // When inserting a label identifier into instr. pool
#define PUTCODE(...) cb_putcode(cb, __VA_ARGS__, END_OPCODES)
#define PUTLABEL(x) cb_putlabel(cb, x)

#pragma endregion

#pragma region Opcodes

// Opcode Definitions
#define RETURN_OP 1
#define LDCONST_OP 16
#define LDNULL_OP 17
#define LDTRUE_OP 18
#define LDFALSE_OP 19
#define GETVAR_OP 20
#define GETFUN_OP 23
#define CALL_OP 38
#define CHECKFUN_OP 28
#define PUSHCONSTARG_OP 34
#define PUSHTRUEARG_OP 36
#define PUSHFALSEARG_OP 37
#define PUSHNULLARG_OP 35
#define MAKEPROM_OP 29
#define SETTAG_OP 31
#define DOTSERR_OP 60
#define DDVAL_OP 21
#define DOMISSING_OP 30
#define DODOTS_OP 32
#define DDVAL_MISSOK_OP 93
#define SWITCH_OP 102
#define BASEGUARD_OP 123
#define POP_OP 4
#define MAKECLOSURE_OP 41
#define GETINTLBUILTIN_OP 27
#define GETBUILTIN_OP 26
#define CALLBUILTIN_OP 39
#define VISIBLE_OP 94
#define PUSHARG_OP 33
#define GETVAR_MISSOK_OP 92
#define RETURNJMP_OP 103
#define CALLSPECIAL_OP 40
#define SETVAR_OP 22
#define INVISIBLE_OP 15
#define BRIFNOT_OP 3
#define GOTO_OP 2
#define AND1ST_OP 88
#define AND2ND_OP 89
#define OR1ST_OP 90
#define OR2ND_OP 91
#define STARTLOOPCNTXT_OP 7
#define ENDLOOPCNTXT_OP 8
#define DOLOOPNEXT_OP 9
#define DOLOOPBREAK_OP 10
#define STARTFOR_OP 11
#define STEPFOR_OP 12
#define ENDFOR_OP 13
#define UMINUS_OP 42
#define UPLUS_OP 43
#define ADD_OP 44
#define SUB_OP 45
#define MUL_OP 46
#define DIV_OP 47
#define EXPT_OP 48
#define SQRT_OP 49
#define EXP_OP 50
#define LOG_OP 116
#define LOGBASE_OP 117
#define MATH1_OP 118
#define EQ_OP 51
#define NE_OP 52
#define LT_OP 53
#define LE_OP 54
#define GE_OP 55
#define GT_OP 56
#define AND_OP 57
#define OR_OP 58
#define NOT_OP 59
#define SETVAR2_OP 95
#define STARTASSIGN_OP 61
#define ENDASSIGN_OP 62
#define STARTASSIGN2_OP 96
#define ENDASSIGN2_OP 97
#define INCLNKSTK_OP 127
#define DECLNKSTK_OP 128
#define SETTER_CALL_OP 98
#define GETTER_CALL_OP 99
#define SWAP_OP 100
#define DUP2ND_OP 101
#define DOLLAR_OP 73
#define DOLLARGETS_OP 74
#define INCLNK_OP 124
#define DECLNK_OP 125
#define DECLNK_N_OP 126
#define INCLNKSTK_OP 127
#define DECLNKSTK_OP 128
#define STARTSUBASSIGN_OP 65
#define DFLTSUBASSIGN_OP 66
#define VECSUBASSIGN_OP 86
#define MATSUBASSIGN_OP 87
#define SUBASSIGN_N_OP 114
#define STARTSUBASSIGN_N_OP 105
#define STARTSUBASSIGN2_N_OP 111
#define DFLTSUBASSIGN2_OP 72
#define STARTSUBASSIGN2_OP 71
#define VECSUBASSIGN2_OP 108
#define MATSUBASSIGN2_OP 109
#define MATSUBSET2_OP 107
#define SUBASSIGN2_N_OP 115
#define STARTSUBSET_OP 63
#define DFLTSUBSET_OP 64
#define DFLTSUBSET2_OP 70
#define VECSUBSET_OP 84
#define MATSUBSET_OP 85
#define STARTSUBSET_N_OP 104
#define SUBSET2_N_OP 113
#define VECSUBSET2_OP 106
#define SUBSET_N_OP 112
#define STARTSUBSET2_OP 69
#define STARTSUBSET2_N_OP 110
#define COLON_OP 120
#define SEQALONG_OP 121
#define SEQLEN_OP 122
#define ISNULL_OP 75
#define ISLOGICAL_OP 76
#define ISINTEGER_OP 77
#define ISDOUBLE_OP 78
#define ISCOMPLEX_OP 79
#define ISCHARACTER_OP 80
#define ISSYMBOL_OP 81
#define ISOBJECT_OP 82
#define DOTCALL_OP 119

#pragma endregion

#pragma region Data Structures

typedef struct {

  int optimize_level;
  bool suppress_all;
  bool suppress_no_super_assign;
  bool suppress_all_undef;
  int num_suppress_vars;
  const char **suppress_undefined_vars;

} CompilerOptions;

typedef struct LoopInfo {

  bool null;                      // Is this a valid loop context?
  int loop_label_id;              // Label ID for the start of the loop
  int end_label_id;               // Label ID for the end of the loop
  bool goto_ok;                   // Can a simple GOTO be used

} LoopInfo;

// An arena gives the many small blocks of one compile. It takes the blocks
// from chunks of R_alloc(), thus they live until the .Call returns. Each
// entry point keeps its arena on the C stack. Thus a nested compile, for
// example from a calling handler, cannot change the arena of the outer
// compile. The code that makes a message uses R_alloc(), because it runs
// only for a note or an error.
typedef struct Arena {

  char *next;                     // Start of the free part of the chunk
  size_t left;                    // Number of free bytes in the chunk

} Arena;

typedef struct CompilerContext {

  bool toplevel;                  // Is this a top-level expression?
  bool tailcall;                  // Is this in tail position?
  bool need_return_jmp;           // Does return() need a longjmp?

  CompilerOptions options;

  // Other structures
  Arena *arena;                   // A pointer, because the copies of a context must use one arena
  struct CompilerEnv *env;        // Current compilation environment
  struct LoopInfo loop;           // Current loop context (NULL if not in a loop)

  SEXP call;                      //Current R call being compiler (used for error messages)

} CompilerContext;

typedef struct NamesList {        // List of discovered variable names

  const char **vars;             // List of strings, the actual names
  int count;

} NamesList;

typedef struct EnvFrame {

  NamesList extra_vars;           // Vector of local variables discovered by the compiler
  struct EnvFrame *parent;        // Pointer to parent frame

} EnvFrame;

typedef struct CompilerEnv {

  struct EnvFrame *top_frame;     // Current frame being compiled
  SEXP r_env;                     // R environment object
  SEXP top_env;                   // topenv() of r_env

} CompilerEnv;

typedef struct LabelTable {

  int *table;                      // Dynamic array of labels, ID corresponds to index
  int capacity;                    // Array capacity
  int labels_issued;               // Number of labels issued so far

} LabelTable;

// It must be a power of two, because cb_putconst() selects a slot with a mask.
#define RECENT_CONST_SLOTS 32

typedef struct CodeBuffer {

  Arena *arena;                   // Arena of the compile, for cb_putcode() and cb_putconst()

  // Instruction stream
  int *code;                      // Dynamic array of integers
  int code_count;                 // Current size of the code array
  int code_capacity;              // Current capacity of the code array

  // Constant pool
  SEXP constant_pool_handle;      // Handle to preserve the constant pool, single item list
  SEXP constant_pool;             // R List object
  SEXP *const_items;              // The items of constant_pool, read without VECTOR_ELT()
  int const_count;                // Number of constants in the pool
  int const_capacity;             // Capacity of the constant pool
  unsigned int *const_hash;       // Hash of each const pool entry
  int *const_table;               // Hash table of pool indices, -1 is an empty slot
  int const_table_size;           // Number of slots in const_table, a power of 2

  // Label management
  struct LabelTable label_table;

  // Source tracking
  int *expr_buf;                  // Buffer for expressions
  int *srcref_buf;                // Buffer for source references

  SEXP current_expr;
  SEXP current_srcref;

  int expr_const_idx;              // Pool index of the last current_expr, -1 if none
  int srcref_const_idx;            // Pool index of the last current_srcref, -1 if none
  int recent_const_idx[RECENT_CONST_SLOTS]; // Pool indices of recent items by address, -1 if none

  bool srcref_tracking_on;         // Is source reference tracking on
  bool expr_tracking_on;           // Is expression tracking on

  struct SwitchPatch *switch_patches;    // Linked list head of switch statement patches
  struct SwitchPatch *patch_tail;        // O(1) append

} CodeBuffer;

typedef struct SwitchPatch {

  bool has_char_labels;
  int char_code_offset;            // Where to patch the char INTSXP index
  int n_char;                      // Length of char labels array
  int *char_labels;                // Array of label IDs (with default at the end)

  // Numeric Labels Data (Always used)
  int num_code_offset;             // Where to patch the num INTSXP index
  int n_num;                       // Length of num labels array
  int *num_labels;                 // Array of label IDs (with default at the end)

  struct SwitchPatch *next;

} SwitchPatch;

// Information about a variable
typedef struct VarInfo {

  EnvFrame *defining_frame;        // The frame in which the variable is defined if local
  SEXP env;                        // The env in which the variable is defined if not local
  bool found;

} VarInfo;

typedef struct Loc {               // Location tracking utility
  bool is_null;                    // expr & srcref are populated or not
  SEXP expr;
  SEXP srcref;
} Loc;

typedef struct Folded {            // Constant folding result

  bool folded;                     // Folding success flag
  SEXP value;                      // Result if fold successful

} Folded;

typedef bool (*HandlerFn)(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
typedef bool (*SetterHandlerFn)(SEXP afun, SEXP place, SEXP origplace, SEXP call, CodeBuffer *cb, CompilerContext *cntxt);

typedef enum {
  BASE,
  STAT,
  NO
} Inline;

typedef struct InlineHandler {

  char func_name[256];            // Name of the function being inlined
  HandlerFn handler;              // Function pointer to the inlining handler

} InlineHandler;

typedef struct SetterInlineHandler {

  char func_name[256];            // Name of the function being inlined
  SetterHandlerFn handler;        // Function pointer to the inlining handler

} SetterInlineHandler;

typedef struct InlineInfo {

  SEXP env;                       // Environment where the function is defined

  bool can_inline;                // Can this function be inlined
  bool guard_needed;              // Is a type guard needed

  Inline in;

} InlineInfo;

#pragma endregion

#pragma region o0 Function Declarations

CodeBuffer *make_code_buffer(Arena *arena, SEXP preseed, Loc loc);

// Source location tracking with helpers
Loc cb_savecurloc(CodeBuffer *cb);
void cb_restorecurloc(CodeBuffer *cb, Loc saved);
void cb_setcurloc(CodeBuffer *cb, SEXP expr, SEXP sref);
void cb_setcurexpr(CodeBuffer *cb, SEXP expr);
SEXP get_expr_srcref(SEXP expr);
SEXP extract_srcref(SEXP sref, int idx);
SEXP get_block_srcref(SEXP block_sref, int idx);

// Label management
int cb_makelabel(CodeBuffer *cb);
void cb_putlabel(CodeBuffer *cb, int label_id);
void cb_patchlabels(CodeBuffer *cb);
void ensure_label_capacity(Arena *arena, LabelTable *lt, int needed_index);

// Code emission and constant pool management
void cb_putcode(CodeBuffer *cb, ...);
int cb_putconst(CodeBuffer *cb, SEXP item);
void cb_putswitch(CodeBuffer *cb, int *int_labels, int int_count, int int_pos, int *char_labels, int char_count, int char_pos);

// Constructors for various compiler contexts etc
CompilerEnv *make_cenv(Arena *arena, SEXP env);
CompilerEnv *make_fun_env(SEXP forms, SEXP body, CompilerContext *cntxt);
CompilerContext *make_toplevel_ctx(Arena *arena, CompilerEnv *cenv, SEXP options);
CompilerContext *make_function_ctx(CompilerContext *cntxt, CompilerEnv *fenv, SEXP forms, SEXP body);
CompilerContext *make_call_ctx(CompilerContext *cntxt, SEXP call);
CompilerContext *make_non_tail_call_ctx(CompilerContext *cntxt);
CompilerContext *make_no_value_ctx(CompilerContext *cntxt);
CompilerContext *make_loop_ctx(CompilerContext *cntxt, int loop_label, int end_label);
CompilerContext *make_arg_ctx(CompilerContext *cntxt);
CompilerContext *make_promise_ctx(CompilerContext *cntxt);

// Environment manipulation
void add_cenv_vars(Arena *arena, CompilerEnv *cenv, NamesList vars);
void add_cenv_frame(Arena *arena, CompilerEnv *cenv, NamesList vars);

// Compilation functions
void cmp(SEXP e, CodeBuffer *cb, CompilerContext *cntxt, bool missing_ok, bool setloc);
void cmp_const(SEXP val, CodeBuffer *cb, CompilerContext *cntxt);
void cmp_sym(SEXP sym, CodeBuffer *cb, CompilerContext *cntxt, bool missing_ok);
void cmp_call(SEXP call, CodeBuffer *cb, CompilerContext *cntxt, bool inline_ok);
void cmp_call_sym_fun(SEXP fun, SEXP args, SEXP call, CodeBuffer *cb, CompilerContext *cntxt);
void cmp_call_expr_fun(SEXP fun, SEXP args, SEXP call, CodeBuffer *cb, CompilerContext *cntxt);
void cmp_call_args(SEXP args, CodeBuffer *cb, CompilerContext *cntxt, bool nse);
void cmp_tag(SEXP tag, CodeBuffer *cb);
void cmp_const_arg(SEXP a, CodeBuffer *cb, CompilerContext *cntxt);

SEXP cmpfun(SEXP f, SEXP compiler_options);

// Misc
bool find_var(SEXP var, CompilerContext *cntxt);
NamesList find_locals_list(SEXP elist, SEXP e, CompilerContext *cntxt);
SEXP gen_code(SEXP e, CompilerContext *cntxt, Loc loc);
SEXP get_assigned_var(SEXP var, CompilerContext *cntxt);
bool may_call_browser(SEXP expr, CompilerContext *cntxt, const char *gnur_call);
bool may_call_browser_list(SEXP exprlist, CompilerContext *cntxt);
void R_init_crbcc(DllInfo *dll);
VarInfo find_cenv_var(SEXP var, CompilerEnv *cenv);
bool find_loc_var(SEXP var, CompilerContext *cntxt);
SEXP code_buf_code(CodeBuffer *cb, CompilerContext *cntxt);
bool is_ddsym(SEXP sym);
SEXP find_fun_def(SEXP fun_sym, CompilerContext *cntxt);
bool check_call(SEXP def, SEXP call, const char **emsg);
bool any_dots(SEXP args);
static bool is_base_var(SEXP sym, CompilerContext *cntxt);
static SEXP R_bcVersion();
static NamesList union_sets(Arena *arena, NamesList a, NamesList b);
Folded constant_fold(SEXP e, CompilerContext *cntxt, Loc loc);

// Inlining mechanism
bool try_inline(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
InlineInfo get_inline_info(SEXP sym, CompilerContext *cntxt, bool guard_ok);
bool get_inline_handler(SEXP sym, InlineInfo info, HandlerFn *found);

#pragma endregion

#pragma region Inline function declarations

// Inline handlers
bool inline_left_brace(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_function(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_return(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_if(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_left_parenthesis(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_and(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_or(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_repeat(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_next(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_break(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_while(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_for(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_plus(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_minus(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_mul(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_div(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_pow(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_exp(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_sqrt(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_log(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool cmp_math_1(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_eq(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_neq(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_lt(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_le(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_ge(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_gt(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_and2(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_or2(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_not(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_subset(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_subset2(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool cmp_multi_colon(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_required(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_with(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_colon(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_seq_along(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_seq_len(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_dollar(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool cmp_simple_internal(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool cmp_dot_internal_call(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_c_call(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_switch(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);

bool inline_is_character(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_is_complex(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_is_double(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_is_integer(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_is_logical(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_is_name(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_is_null(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_is_object(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_is_symbol(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);

bool cmp_assign(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);
bool dollar_setter_inline_handler(SEXP afun, SEXP place, SEXP orig, SEXP call, CodeBuffer *cb, CompilerContext *cntxt);
bool at_setter_inline_handler(SEXP afun, SEXP place, SEXP orig, SEXP call, CodeBuffer *cb, CompilerContext *cntxt);
bool dollar_getter_inline_handler(SEXP call, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_subassign_setter(SEXP afun, SEXP place, SEXP orig, SEXP call, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_subassign2_setter(SEXP afun, SEXP place, SEXP orig, SEXP call, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_subset_getter(SEXP call, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_subset2_getter(SEXP call, CodeBuffer *cb, CompilerContext *cntxt);
bool inline_local(SEXP e, CodeBuffer *cb, CompilerContext *cntxt);

SEXP inline_simple_internal_call(SEXP e, SEXP def);
bool simple_formals(SEXP def);
bool simple_args(SEXP icall, SEXP forms);
bool is_simple_internal(SEXP def);

#pragma endregion

#pragma region Constants

static const char *default_suppress_vars[] = {
  ".Generic", ".Method", ".Random.seed", ".self"
};

static const char *const_names[] = {
  "pi", "T", "F",
  NULL
};

static const char *fold_funs[] = {
  "+", "-", "*", "/", "^", "(",
  ">", ">=", "==", "!=", "<", "<=", "||", "&&", "!",
  "|", "&", "%%",
  "c", "rep", ":",
  "abs", "acos", "acosh", "asin", "asinh", "atan", "atan2",
  "atanh", "ceiling", "choose", "cos", "cosh", "exp", "expm1",
  "floor", "gamma", "lbeta", "lchoose", "lgamma", "log", "log10",
  "log1p", "log2", "max", "min", "prod", "range", "round",
  "seq_along", "seq.int", "seq_len", "sign", "signif",
  "sin", "sinh", "sqrt", "sum", "tan", "tanh", "trunc",
  "baseenv", "emptyenv", "globalenv",
  "Arg", "Conj", "Im", "Mod", "Re",
  NULL
};

static const char *language_funs[] = {
  "^", "~", "<", "<<-", "<=", "<-", "=", "==", ">", ">=",
  "|", "||", "-", ":", "!", "!=", "/", "(", "[", "[<-", "[[",
  "[[<-", "{", "@", "$", "$<-", "*", "&", "&&", "%/%", "%*%",
  "%%", "+", "::", ":::", "@<-",
  "break", "for", "function", "if", "next", "repeat", "while",
  "local", "return", "switch",
  NULL
};

static const char *math1funs[] = {
  "floor", "ceiling", "sign",
  "expm1", "log1p",
  "cos", "sin", "tan", "acos", "asin", "atan",
  "cosh", "sinh", "tanh", "acosh", "asinh", "atanh",
  "lgamma", "gamma", "digamma", "trigamma",
  "cospi", "sinpi", "tanpi",
  NULL
};

static const char *safe_base_internals[] = {
  "atan2", "besselY", "beta", "choose", "drop", "inherits", "is.vector", "lbeta",
  "lchoose", "nchar", "polyroot", "typeof", "vector", "which.max", "which.min",
  "is.loaded", "identical", "match", "rep.int", "rep_len",
  NULL
};

static const char *safe_stats_internals[] = {
  "dbinom", "dcauchy", "dgeom", "dhyper", "dlnorm", "dlogis",
  "dnorm", "dpois", "dunif", "dweibull", "fft", "mvfft",
  "pbinom", "pcauchy", "pgeom", "phyper", "plnorm", "plogis",
  "pnorm", "punif", "pweibull", "qbinom", "qcauchy", "qgeom",
  "qhyper", "qlnorm", "qlogis", "qnorm", "qpois", "qunif",
  "qweibull", "rbinom", "rcauchy", "rgeom", "rhyper", "rlnorm", "rlogis",
  "rnorm", "rpois", "rsignrank", "runif", "rweibull", "rwilcox", "ptukey", "qtukey",
  NULL
};

#pragma endregion

#define ARENA_CHUNK 8192
#define ARENA_MAX 1024

static void *arena_alloc(Arena *arena, size_t n, size_t size) {
  // Compare n before the multiplication. Thus n * size cannot overflow, and
  // R_alloc() gives the error for a negative or a very large n.
  if (n > ARENA_MAX / size)
    return R_alloc(n, size);
  size_t bytes = (n * size + 15) & ~(size_t) 15;
  if (bytes > arena->left) {
    arena->next = R_alloc(ARENA_CHUNK, 1);
    arena->left = ARENA_CHUNK;
  }
  void *p = arena->next;
  arena->next += bytes;
  arena->left -= bytes;
  return p;
}

#pragma region Notifications

static char *ralloc_strdup(const char *src) {
  size_t n = strlen(src) + 1;
  char *dst = (char *) R_alloc(n, sizeof(char));
  memcpy(dst, src, n);
  return dst;
}

static void get_loc_file_line(Loc loc, const char **file, int *line) {
  *file = NULL;
  *line = -1;

  if (loc.is_null || loc.srcref == R_NilValue) {
    return;
  }

  SEXP utils_ns = PROTECT(R_FindNamespace(Rf_mkString("utils")));
  if (utils_ns == R_UnboundValue || TYPEOF(utils_ns) != ENVSXP) {
    UNPROTECT(1); // utils_ns
    return;
  }

  SEXP getSrcFilename = PROTECT(R_getVarEx(Rf_install("getSrcFilename"), utils_ns, TRUE, R_UnboundValue));
  SEXP getSrcLocation = PROTECT(R_getVarEx(Rf_install("getSrcLocation"), utils_ns, TRUE, R_UnboundValue));

  if (getSrcFilename != R_UnboundValue) {
    int err = 0;
    SEXP call_fn = PROTECT(Rf_lang2(getSrcFilename, loc.srcref));
    SEXP fn = PROTECT(R_tryEval(call_fn, utils_ns, &err));
    if (!err && TYPEOF(fn) == STRSXP && Rf_length(fn) >= 1) {
      SEXP s = STRING_ELT(fn, 0);
      if (s != NA_STRING) {
        *file = ralloc_strdup(CHAR(s));
      }
    }
    UNPROTECT(2); // call_fn, fn
  }

  if (getSrcLocation != R_UnboundValue) {
    int err = 0;
    SEXP what = PROTECT(Rf_mkString("line"));
    SEXP call_ln = PROTECT(Rf_lang3(getSrcLocation, loc.srcref, what));
    SEXP ln = PROTECT(R_tryEval(call_ln, utils_ns, &err));
    if (!err && TYPEOF(ln) == INTSXP && Rf_length(ln) >= 1 && INTEGER(ln)[0] != NA_INTEGER) {
      *line = INTEGER(ln)[0];
    } else if (!err && TYPEOF(ln) == REALSXP && Rf_length(ln) >= 1) {
      *line = (int) REAL(ln)[0];
    }
    UNPROTECT(3); //what, call_ln, ln
  }

  UNPROTECT(3); // utils_ns, getSrcFilename, getSrcLocation
}

static char *add_loc_string(const char *msg, Loc loc) {
  if (!msg) msg = "";

  const char *file = NULL;
  int line = -1;
  get_loc_file_line(loc, &file, &line);

  int needed = (int) strlen(msg) + 1;
  if (file && line > 0) needed += (int) strlen(file) + 32;

  char *full = (char *) R_alloc(needed, sizeof(char));
  if (file && line > 0) {
    snprintf(full, needed, "%s at %s:%d", msg, file, line);
  } else {
    snprintf(full, needed, "%s", msg);
  }

  return full;
}

static void cntxt_warn(const char *msg, CompilerContext *cntxt, Loc loc) {
  if (!msg) return;
  (void) cntxt;

  char *full = add_loc_string(msg, loc);
  // GNU R writes cat(paste("Note:", msg, "\n")) which will add space before "\n".
  Rprintf("Note: %s \n", full);
}

static void cntxt_stop(const char *msg, CompilerContext *cntxt, Loc loc) {
  char *full = add_loc_string(msg, loc);

  SEXP simple_error_sym = Rf_install("simpleError");
  SEXP stop_sym = Rf_install("stop");

  SEXP msg_sexp = PROTECT(Rf_mkString(full));
  SEXP call_obj = (cntxt && cntxt->call != R_NilValue) ? cntxt->call : R_NilValue;
  // Quote the call. Rf_eval() must not evaluate the code of the user.
  SEXP quoted_call = PROTECT(Rf_lang2(Rf_install("quote"), call_obj));
  SEXP se_call = PROTECT(Rf_lang3(simple_error_sym, msg_sexp, quoted_call));
  SEXP cond = PROTECT(Rf_eval(se_call, R_BaseEnv));
  SEXP stop_call = PROTECT(Rf_lang2(stop_sym, cond));

  Rf_eval(stop_call, R_BaseEnv);

  UNPROTECT(5);
}

static void notify_wrong_dots_use(SEXP var, CompilerContext *cntxt, Loc loc) {
  if (cntxt->options.suppress_all) return;

  const char *v = CHAR(PRINTNAME(var));

  char msg[256];
  snprintf(msg, sizeof(msg), "%s may be used in an incorrect context", v);
  cntxt_warn(msg, cntxt, loc);
}

static bool suppress_undef(SEXP name, CompilerContext *cntxt) {
  if (cntxt->options.suppress_all) return true;
  if (cntxt->options.suppress_all_undef) return true;

  if (TYPEOF(name) != SYMSXP) return false;
  const char *nm = CHAR(PRINTNAME(name));

  for (int i = 0; i < cntxt->options.num_suppress_vars; i++) {
    const char *s = cntxt->options.suppress_undefined_vars[i];
    if (s && strcmp(nm, s) == 0) return true;
  }
  return false;
}

static void notify_undef_var(SEXP var, CompilerContext *cntxt, Loc loc) {
  if (suppress_undef(var, cntxt)) return;

  const char *nm = (TYPEOF(var) == SYMSXP) ? CHAR(PRINTNAME(var)) : "<unknown>";
  char msg[512];
  snprintf(msg, sizeof(msg), "no visible binding for global variable '%s'", nm);
  cntxt_warn(msg, cntxt, loc);
}

static void notify_undef_fun(SEXP fun, CompilerContext *cntxt, Loc loc) {
  if (suppress_undef(fun, cntxt)) return;

  const char *nm = "<unknown>";
  if (TYPEOF(fun) == SYMSXP) nm = CHAR(PRINTNAME(fun));

  char msg[512];
  snprintf(msg, sizeof(msg), "no visible global function definition for '%s'", nm);
  cntxt_warn(msg, cntxt, loc);
}

static void notify_bad_assign_fun(CompilerContext *cntxt, Loc loc) {
  if (cntxt->options.suppress_all) return;
  cntxt_warn("invalid function in complex assignment", cntxt, loc);
}

static void notify_no_super_assign_var(SEXP symbol, CompilerContext *cntxt, Loc loc) {
  if (cntxt->options.suppress_all) return;
  if (cntxt->options.suppress_no_super_assign) return;

  const char *nm = (TYPEOF(symbol) == SYMSXP) ? CHAR(PRINTNAME(symbol)) : "<unknown>";

  char msg[512];
  snprintf(msg, sizeof(msg), "no visible binding for '<<-' assignment to '%s'", nm);
  cntxt_warn(msg, cntxt, loc);
}

static void notify_wrong_arg_count(SEXP fun, CompilerContext *cntxt, Loc loc) {
  if (cntxt->options.suppress_all) return;
  const char *name = CHAR(PRINTNAME(fun));
  char msg[512];
  snprintf(msg, sizeof(msg), "wrong number of arguments to '%s'", name);
  cntxt_warn(msg, cntxt, loc);
}

static void notify_wrong_break_next(SEXP fun, CompilerContext *cntxt, Loc loc) {
  if (cntxt->options.suppress_all) return;

  const char *name = CHAR(PRINTNAME(fun));
  char msg[512];
  snprintf(msg, sizeof(msg),
           "%s used in wrong context: no loop is visible",
           name);
  cntxt_warn(msg, cntxt, loc);
}

static void notify_local_fun(SEXP fun, CompilerContext *cntxt, Loc loc) {
  // Does nothing, remove?

  (void) fun;
  (void) cntxt;
  (void) loc;
}

static void notify_bad_call(const char *msg, CompilerContext *cntxt, Loc loc) {
  if (cntxt->options.suppress_all) return;
  cntxt_warn(msg, cntxt, loc);
}

static void notify_multiple_switch_defaults(CompilerContext *cntxt, Loc loc) {
  if (cntxt->options.suppress_all) return;
  cntxt_warn("more than one default provided in switch() call", cntxt, loc);
}

static void notify_no_switch_cases(CompilerContext *cntxt, Loc loc) {
  if (cntxt->options.suppress_all) return;
  cntxt_warn("'switch' with no alternatives", cntxt, loc);
}

static void notify_assign_syntactic_fun(NamesList funs, CompilerContext *cntxt, Loc loc) {
  if (cntxt->options.suppress_all) return;
  if (funs.count <= 0) return;

  const char *prefix = (funs.count == 1)
                           ? "local assignment to syntactic function:  "
                           : "local assignments to syntactic functions:  ";

  // GNU R gives the names in the order of ls(), thus sort them with sort().
  SEXP names = PROTECT(Rf_allocVector(STRSXP, funs.count));
  for (int i = 0; i < funs.count; i++)
    SET_STRING_ELT(names, i, Rf_mkChar(funs.vars[i]));
  SEXP sort_call = PROTECT(Rf_lang2(Rf_install("sort"), names));
  SEXP sorted = PROTECT(Rf_eval(sort_call, R_BaseEnv));
  for (int i = 0; i < funs.count; i++)
    funs.vars[i] = CHAR(STRING_ELT(sorted, i));

  int total_len = (int) strlen(prefix) + 1;
  for (int i = 0; i < funs.count; i++) {
    total_len += (int) strlen(funs.vars[i]);
    if (i + 1 < funs.count) total_len += 2;
  }

  char *msg = (char *) R_alloc(total_len, sizeof(char));
  msg[0] = '\0';
  strcat(msg, prefix);

  for (int i = 0; i < funs.count; i++) {
    strcat(msg, funs.vars[i]);
    if (i + 1 < funs.count) strcat(msg, ", ");
  }

  cntxt_warn(msg, cntxt, loc);
  UNPROTECT(3); // names, sort_call, sorted
}

static char *format_bad_assignment_msg(SEXP expr) {
  // Quote the expression. Rf_eval() must not evaluate it.
  SEXP quoted_expr = PROTECT(Rf_lang2(Rf_install("quote"), expr));
  SEXP deparse_call = PROTECT(Rf_lang2(Rf_install("deparse"), quoted_expr));
  SEXP de = PROTECT(Rf_eval(deparse_call, R_BaseEnv));

  if (TYPEOF(de) != STRSXP || Rf_length(de) == 0) {
    char *fallback = (char *) R_alloc(15, sizeof(char));
    snprintf(fallback, 15, "bad assignment");
    UNPROTECT(3);
    return fallback;
  }

  if (Rf_length(de) == 1) {
    SEXP s = STRING_ELT(de, 0);
    if (s == NA_STRING) {
      char *fallback = (char *) R_alloc(15, sizeof(char));
      snprintf(fallback, 15, "bad assignment");
      UNPROTECT(3);
      return fallback;
    }
    // Make the text as pasteExpr() of GNU R does. sQuote() gives the quotes
    // of the locale.
    SEXP sq_call = PROTECT(Rf_lang2(Rf_install("sQuote"), de));
    SEXP quoted_line = PROTECT(Rf_eval(sq_call, R_BaseEnv));
    const char *line = CHAR(STRING_ELT(quoted_line, 0));
    int needed = 16 + (int) strlen(line) + 1;
    char *msg = (char *) R_alloc(needed, sizeof(char));
    snprintf(msg, needed, "bad assignment: %s", line);
    UNPROTECT(5);
    return msg;
  }

  int needed = 17; // "bad assignment: " + nul
  for (R_xlen_t i = 0; i < Rf_length(de); i++) {
    SEXP s = STRING_ELT(de, i);
    if (s != NA_STRING) {
      needed += 6 + (int) strlen(CHAR(s));
    }
  }

  char *msg = (char *) R_alloc(needed, sizeof(char));
  strcpy(msg, "bad assignment: ");

  // pasteExpr() of GNU R calls paste(prefix, deparse(e), collapse = "").
  // paste() puts a space between the prefix and each line.
  for (R_xlen_t i = 0; i < Rf_length(de); i++) {
    SEXP s = STRING_ELT(de, i);
    if (s != NA_STRING) {
      strcat(msg, "\n     ");
      strcat(msg, CHAR(s));
    }
  }

  UNPROTECT(3);
  return msg;
}

#pragma endregion

#pragma region o0

static bool is_in_c_set(const char *str, const char *set[]) {
  if (str == NULL) return false;

  // Most names are different in the first character. This test is faster
  // than a call to strcmp().
  for (int i = 0; set[i] != NULL; i++) {
    if (str[0] == set[i][0] && strcmp(str, set[i]) == 0) {
      return true;
    }
  }
  return false;
}

static bool is_const_mode(SEXP e) {

  SEXPTYPE t = TYPEOF(e);
  return (t == INTSXP || t == REALSXP || t == LGLSXP || t == NILSXP || t == CPLXSXP || t == STRSXP);
}

Folded check_const(SEXP e) {

  const int MAX_CONST_SIZE = 10;

  // Rf_length() stops for a long vector, for example the result of 1:1e10.
  // Rf_xlength() does not allocate the elements of a compact sequence.
  if (is_const_mode(e) && Rf_xlength(e) <= MAX_CONST_SIZE) {

    Folded res = { true, e };
    return res;
  }

  return (Folded) { false, R_NilValue };
}

static Folded constant_fold_sym(SEXP var, CompilerContext *cntxt) {

  if (is_in_c_set(CHAR(PRINTNAME(var)), const_names)) {

    if (is_base_var(var, cntxt)) {

      SEXP val = R_getVar(var, R_BaseNamespace, FALSE);

      if (TYPEOF(val) == PROMSXP) {
        int err = 0;
        val = R_tryEval(var, R_BaseNamespace, &err);
        if (err) return (Folded) { false, R_NilValue };
      }

      return check_const(val);
    }
  }

  return (Folded) { false, R_NilValue };
}

static SEXP get_fold_fun(SEXP var, CompilerContext *cntxt) {

  if (is_in_c_set(CHAR(PRINTNAME(var)), fold_funs) && is_base_var(var, cntxt)) {

    SEXP val = R_getVar(var, R_BaseNamespace, FALSE);

    if (Rf_isFunction(val))
      return val;
  }

  return R_NilValue;
}

// data is { call, env }.
static SEXP fold_eval(void *data) {
  SEXP *ce = (SEXP *) data;
  return Rf_eval(ce[0], ce[1]);
}

static SEXP fold_condition(SEXP cond, void *data) {
  (void) cond;
  *(bool *) data = true;
  return R_NilValue;
}

// True if the fold cannot signal an error or a warning, thus needs no
// R_tryCatch(), which is costly: + - * / of numeric scalars (for example -1
// or -1L) and c() of atomic vectors, without attributes or names. Not + - *
// of two integers: they can overflow. Not ^: (-Inf)^1e308 warns.
static bool fold_cannot_signal(SEXP fun, SEXP args) {

  static SEXP arith_funs[4];
  static SEXP c_fun = NULL;

  if (c_fun == NULL) {
    const char *ops[] = { "+", "-", "*", "/" };
    for (int i = 0; i < 4; i++)
      arith_funs[i] = R_getVar(Rf_install(ops[i]), R_BaseEnv, FALSE);
    c_fun = R_getVar(Rf_install("c"), R_BaseEnv, FALSE);
  }

  bool arith = false;
  for (int i = 0; i < 4; i++)
    if (fun == arith_funs[i])
      arith = true;

  if (!arith && fun != c_fun)
    return false;

  int n = 0;
  bool any_real = false;
  SEQ_ALONG(s, args) {
    SEXP a = CAR(s);
    n++;

    if (TAG(s) != R_NilValue || ANY_ATTRIB(a))
      return false;

    if (arith) {
      if (XLENGTH(a) != 1)
        return false;
      switch (TYPEOF(a)) {
        case REALSXP:
          any_real = true;
          break;
        case LGLSXP:
        case INTSXP:
          break;
        default:
          return false;
      }
    } else {
      switch (TYPEOF(a)) {
        case LGLSXP:
        case INTSXP:
        case REALSXP:
        case CPLXSXP:
        case STRSXP:
          break;
        default:
          return false;
      }
    }
  }

  if (!arith)
    return true;

  // Only + and - have a unary form. `*`(2) and `/`(2) give an error.
  // Unary - cannot overflow: -NA_integer_ is NA_integer_.
  if (n == 1)
    return fun == arith_funs[0] || fun == arith_funs[1];

  // With a double operand, R uses double arithmetic, which does not warn.
  // On integers, + - * can overflow and warn, but / gives a double.
  return n == 2 && (any_real || fun == arith_funs[3]);
}

static Folded constant_fold_call(SEXP e, CompilerContext *cntxt) {

  SEXP fun = CAR(e);

  if (TYPEOF(fun) == SYMSXP) {

    SEXP ffun = PROTECT(get_fold_fun(fun, cntxt));

    if (ffun != R_NilValue) {

      int n_args = 0;

      SEQ_ALONG(s, CDR(e)) {
        n_args++;
      }

      // Allocate temporary storage for folded values and their names (tags)
      // We use VECSXP to hold them safely during processing
      SEXP folded_values = PROTECT(Rf_allocVector(VECSXP, n_args));
      SEXP arg_tags = PROTECT(Rf_allocVector(VECSXP, n_args));

      bool ok = true;

      // Iterate original arguments: fold and store
      SEQ_ALONG_IX(s, CDR(e), i) {

        SEXP a = CAR(s);
        SEXP tag = TAG(s);

        if (a == R_MissingArg) {
          ok = false;
          break;
        }

        Loc null_loc = { true, R_NilValue, R_NilValue };
        Folded ce = constant_fold(a, cntxt, null_loc);

        if (ce.folded) {

          if (!is_const_mode(ce.value)) {
            ok = false;
            break;
          }

          SET_VECTOR_ELT(folded_values, i, ce.value);
          SET_VECTOR_ELT(arg_tags, i, tag);  // original name

        } else {

          ok = false;
          break;
        }
      }

      if (ok) {

        SEXP arglist = PROTECT(Rf_allocList(n_args));
        SEXP node = arglist;

        // Build the argument list from back to front
        for (int j = 0; j < n_args; j++) {

          SEXP val = VECTOR_ELT(folded_values, j);
          SEXP tag = VECTOR_ELT(arg_tags, j);

          SETCAR(node, val);

          if (tag != R_NilValue)
            SET_TAG(node, tag);

          node = CDR(node);
        }

        SEXP new_call = PROTECT(LCONS(ffun, arglist));

        // As tryCatch(error =, warning =) in constantFoldCall() of GNU R: an
        // error or a warning gives no fold and no output. Do not use
        // R_tryEval(), which writes the error and does not stop a warning.
        static SEXP fold_conds = NULL;
        if (fold_conds == NULL) {
          fold_conds = Rf_allocVector(STRSXP, 2);
          R_PreserveObject(fold_conds);
          SET_STRING_ELT(fold_conds, 0, Rf_mkChar("error"));
          SET_STRING_ELT(fold_conds, 1, Rf_mkChar("warning"));
        }
        bool failed = false;
        SEXP data[2] = { new_call, cntxt->env->r_env };
        SEXP result = fold_cannot_signal(ffun, arglist)
                        ? fold_eval(data)
                        : R_tryCatch(fold_eval, data, fold_conds, fold_condition, &failed, NULL, NULL);

        if (!failed) {
          PROTECT(result);
          Folded out = check_const(result);
          UNPROTECT(6);  // ffun, result, new_call, arglist, folded_values, arg_tags
          return out;
        }

        UNPROTECT(5);    // ffun, new_call, arglist, folded_values, arg_tags
        return (Folded) { false, R_NilValue };

      } else {
        UNPROTECT(2);    // folded_values, arg_tags
      }
    }

    UNPROTECT(1); //ffun
  }

  return (Folded) { false, R_NilValue };
}

static bool dots_or_missing(SEXP args) {

  SEQ_ALONG(s, args) {
    SEXP val = CAR(s);
    if (val == R_DotsSymbol || val == R_MissingArg) {
      return true;
    }
  }

  return false;
}

Folded constant_fold(SEXP e, CompilerContext *cntxt, Loc loc) {

  SEXPTYPE type = TYPEOF(e);

  switch (type) {
    case LANGSXP:
      return constant_fold_call(e, cntxt);

    case SYMSXP:
      return constant_fold_sym(e, cntxt);

    case PROMSXP:
      cntxt_stop("cannot constant fold literal promises", cntxt, loc);
      return (Folded) { false, R_NilValue };

    case BCODESXP:
      cntxt_stop("cannot constant fold literal bytecode objects", cntxt, loc);
      return (Folded) { false, R_NilValue };

    default:
      return check_const(e);
  }
}

bool cmp_special(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  SEXP fun = CAR(e);

  if (TYPEOF(fun) == CHARSXP) {
    fun = Rf_install(CHAR(fun));
  }

  int ci = PUTCONST(e);
  PUTCODE(CALLSPECIAL_OP, ci);

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);

  return true;
}


void cmp_builtin_args(SEXP args, CodeBuffer *cb, CompilerContext *cntxt, bool missingOK) {

  CompilerContext *ncntxt = make_arg_ctx(cntxt);

  SEQ_ALONG(s, args) {

    SEXP a = CAR(s);
    SEXP n = TAG(s);

    if (a == R_MissingArg) {

      if (missingOK) {

        PUTCODE(DOMISSING_OP);
        cmp_tag(n, cb);

      } else {
        cntxt_stop("missing arguments are not allowed", cntxt, cb_savecurloc(cb));
      }

    } else if (TYPEOF(a) == BCODESXP) {

      cntxt_stop("cannot compile byte code literals in code", cntxt, cb_savecurloc(cb));

    } else if (TYPEOF(a) == PROMSXP) {

      cntxt_stop("cannot compile promise literals in code", cntxt, cb_savecurloc(cb));

    } else {

      if (TYPEOF(a) == SYMSXP) {

        Loc loc = cb_savecurloc(cb);
        Folded ca = constant_fold(a, cntxt, loc);

        if (!ca.folded) {
          cmp_sym(a, cb, ncntxt, missingOK);
          PUTCODE(PUSHARG_OP);
        } else {
          PROTECT(ca.value);
          cmp_const_arg(ca.value, cb, cntxt);
          UNPROTECT(1); // ca.value
        }

      } else if (TYPEOF(a) == LANGSXP) {

        cmp(a, cb, ncntxt, false, true);
        PUTCODE(PUSHARG_OP);

      } else {
        cmp_const_arg(a, cb, cntxt);
      }

      cmp_tag(n, cb);
    }
  }
}


bool cmp_builtin(SEXP e, CodeBuffer *cb, CompilerContext *cntxt, bool internal) {

  SEXP fun = CAR(e);
  SEXP args = CDR(e);

  if (dots_or_missing(args)) {

    return false;

  } else {

    int ci = PUTCONST(fun);

    if (internal)
      PUTCODE(GETINTLBUILTIN_OP);
    else
      PUTCODE(GETBUILTIN_OP);

    PUTCODE(ci);

    cmp_builtin_args(args, cb, cntxt, false);
    ci = PUTCONST(e);

    PUTCODE(CALLBUILTIN_OP, ci);

    if (cntxt->tailcall)
      PUTCODE(RETURN_OP);

    return true;
  }
}


bool any_dots(SEXP args) {

  SEQ_ALONG(s, args) {
    SEXP arg = CAR(s);
    if (arg != R_MissingArg && arg == R_DotsSymbol) {
      return true;
    }
  }
  return false;
}


InlineInfo get_inline_info(SEXP sym, CompilerContext *cntxt, bool guard_ok) {

  const char *name = CHAR(PRINTNAME(sym));
  InlineInfo ret;
  ret.can_inline = false;
  ret.guard_needed = false;
  ret.in = NO;

  if (cntxt->options.optimize_level == 0 || strcmp(name, "standardGeneric") == 0)
    return ret;

  VarInfo info = find_cenv_var(sym, cntxt->env);

  if (!info.found || info.env == NULL)
    return ret;

  if (info.defining_frame != NULL)
    return ret;

  SEXP from = info.env;

  bool is_namespace = R_IsNamespaceEnv(from);
  bool is_base = false;
  bool is_stat = false;

  if (is_namespace) {
    // It's an internal namespace hit
    is_base = (from == R_BaseNamespace);
    if (!is_base) {
      SEXP spec = R_NamespaceEnvSpec(from);
      if (TYPEOF(spec) == STRSXP && Rf_length(spec) > 0) {
        is_stat = (strcmp(CHAR(STRING_ELT(spec, 0)), "stats") == 0);
      }
    }
  } else {

    is_base = (from == R_BaseEnv);

    is_stat = false;
    if (R_IsPackageEnv(from)) {
      SEXP pkg_name = R_PackageEnvName(from);
      if (TYPEOF(pkg_name) == STRSXP && Rf_length(pkg_name) > 0) {
        is_stat = (strcmp(CHAR(STRING_ELT(pkg_name, 0)), "package:stats") == 0);
      }
    }
  }

  if (!is_base && !is_stat) {
    return ret;
  }

  if (is_namespace) {
    // Level 1+ allows namespace hits without guards
    ret.can_inline = true;
    ret.guard_needed = false;
    ret.in = is_base ? BASE : STAT;
    ret.env = from;
  } else {
    // It's a global hit. Check optimization levels 2 and 3.
    if (cntxt->options.optimize_level >= 3 ||
        (cntxt->options.optimize_level >= 2 && is_in_c_set(name, language_funs))) {
      // Level 3, or Level 2 + core language function: No guard needed
      ret.can_inline = true;
      ret.guard_needed = false;
      ret.in = is_base ? BASE : STAT;
      ret.env = from;
    } else if (guard_ok && is_base) {
      // Level 2 + normal base function + guard is allowed
      ret.can_inline = true;
      ret.guard_needed = true;
      ret.in = BASE;
      ret.env = from;
    }
  }

  return ret;
}

bool try_inline(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  InlineInfo info = get_inline_info(CAR(e), cntxt, true);

  if (!info.can_inline) return false;

  HandlerFn handler = NULL;

  if (!get_inline_handler(CAR(e), info, &handler)) return false;

  if (info.guard_needed) {
    bool tailpos = cntxt->tailcall;
    if (tailpos) cntxt->tailcall = false;

    int expridx = PUTCONST(e);
    int endlabel = cb_makelabel(cb);

    PUTCODE(BASEGUARD_OP, expridx, L(endlabel));

    if (!handler(e, cb, cntxt))
      cmp_call(e, cb, cntxt, false);

    PUTLABEL(endlabel);

    if (tailpos) {
      PUTCODE(RETURN_OP);
      cntxt->tailcall = true;
    }

    return true;
  }

  return handler(e, cb, cntxt);
}

void cb_putswitch(CodeBuffer *cb, int *int_labels, int int_count, int int_pos, int *char_labels, int char_count, int char_pos) {

  SwitchPatch *patch = (SwitchPatch *) arena_alloc(cb->arena, 1, sizeof(SwitchPatch));

  patch->has_char_labels = (char_count > 0);

  patch->char_code_offset = char_pos;
  patch->num_code_offset = int_pos;

  patch->n_char = char_count;
  patch->n_num = int_count;

  patch->char_labels = char_labels;
  patch->num_labels = int_labels;
  patch->next = NULL;

  if (cb->switch_patches == NULL) {
    cb->switch_patches = patch;
    cb->patch_tail = patch; // Track the tail for O(1) appends
  } else {
    cb->patch_tail->next = patch;
    cb->patch_tail = patch;
  }
}

void ensure_label_capacity(Arena *arena, LabelTable *lt, int needed_index) {

  if (needed_index < lt->capacity) {
    return; // Enough capacity
  }

  int old_cap = lt->capacity;
  int *old_table = lt->table;

  int new_cap = old_cap == 0 ? 16 : old_cap * 2;

  while (needed_index >= new_cap) {
    new_cap *= 2;
  }

  lt->table = (int *) arena_alloc(arena, new_cap, sizeof(int));
  lt->capacity = new_cap;

  // Initialize new entries to -1 and copy old entries
  for (int i = 0; i < new_cap; i++) {
    if (i < old_cap) {
      lt->table[i] = old_table[i];
    } else {
      lt->table[i] = -1; // Unset
    }
  }
}

// Set the jump target
void cb_putlabel(CodeBuffer *cb, int label_id) {

  int needed_index = label_id;
  ensure_label_capacity(cb->arena, &cb->label_table, needed_index);

  cb->label_table.table[needed_index] = (cb->code_count) + 1;
}

int cb_makelabel(CodeBuffer *cb) {

  cb->label_table.labels_issued++;
  int label_id = cb->label_table.labels_issued;

  return label_id;
}

void cb_patch_switches(CodeBuffer *cb) {

  SwitchPatch *patch = cb->switch_patches;

  while (patch != NULL) {

    if (patch->has_char_labels) {
      SEXP char_sexp = PROTECT(Rf_allocVector(INTSXP, patch->n_char));
      for (int i = 0; i < patch->n_char; i++) {
        INTEGER(char_sexp)[i] = cb->label_table.table[patch->char_labels[i]];
      }
      int char_idx = PUTCONST(char_sexp);
      cb->code[patch->char_code_offset] = char_idx;
      UNPROTECT(1);
    }

    SEXP num_sexp = PROTECT(Rf_allocVector(INTSXP, patch->n_num));
    for (int i = 0; i < patch->n_num; i++) {
      INTEGER(num_sexp)[i] = cb->label_table.table[patch->num_labels[i]];
    }
    int num_idx = PUTCONST(num_sexp);
    cb->code[patch->num_code_offset] = num_idx;
    UNPROTECT(1);

    patch = patch->next;
  }

  cb->switch_patches = NULL;
  if (cb->patch_tail) cb->patch_tail = NULL;
}

void cb_patchlabels(CodeBuffer *cb) {

  for (int i = 0; i < cb->code_count; i++) {

    int code = cb->code[i];
    // Negative value indicates a label reference
    if (code < 0) {
      // Convert to index
      int needed_index = (-(code + 1));

      if (needed_index >= cb->label_table.capacity)
        Rf_error("Unresolved label reference: %d", code);

      int table_result = cb->label_table.table[needed_index];

      if (table_result == -1)
        Rf_error("Unresolved label reference: %d", code);


      cb->code[i] = table_result;
    }
  }

  cb_patch_switches(cb);
}

SEXP extract_srcref(SEXP sref, int idx) {

  if (TYPEOF(sref) == VECSXP && Rf_length(sref) >= idx)
    return VECTOR_ELT(sref, idx - 1);

  if (TYPEOF(sref) == INTSXP && Rf_length(sref) >= 6)
    return sref;

  return R_NilValue;
}

SEXP get_expr_srcref(SEXP expr) {

  SEXP sattr = PROTECT(Rf_getAttrib(expr, SrcrefSymbol));
  SEXP result = extract_srcref(sattr, 1);
  UNPROTECT(1);

  return result;
}

SEXP get_block_srcref(SEXP block_sref, int idx) {
  return extract_srcref(block_sref, idx);
}

Loc cb_savecurloc(CodeBuffer *cb) {
  Loc saved;
  saved.expr = cb->current_expr;
  saved.srcref = cb->current_srcref;
  saved.is_null = false;
  return saved;
}

void cb_restorecurloc(CodeBuffer *cb, Loc saved) {
  if (cb->expr_tracking_on) cb->current_expr = saved.expr;
  if (cb->srcref_tracking_on) cb->current_srcref = saved.srcref;
}

void cb_setcurloc(CodeBuffer *cb, SEXP expr, SEXP sref) {
  if (cb->expr_tracking_on) cb->current_expr = expr;
  if (cb->srcref_tracking_on) cb->current_srcref = sref;
}

void cb_setcurexpr(CodeBuffer *cb, SEXP expr) {
  if (cb->expr_tracking_on) cb->current_expr = expr;

  if (cb->srcref_tracking_on) {
    SEXP sref = get_expr_srcref(expr);

    if (sref != R_NilValue) {
      cb->current_srcref = sref;
    }
  }
}

static bool is_base_var(SEXP sym, CompilerContext *cntxt) {

  InlineInfo info = get_inline_info(sym, cntxt, false);
  return (info.can_inline && info.in == BASE);
}

SEXP find_fun_def(SEXP fun_sym, CompilerContext *cntxt) {

  CompilerEnv *cenv = cntxt->env;
  VarInfo var_info = find_cenv_var(fun_sym, cenv);

  if (var_info.found && var_info.defining_frame == NULL) {
    // As get() in findFunDef() of GNU R, this forces a promise.
    SEXP val = R_getVarEx(fun_sym, var_info.env, FALSE, R_UnboundValue);

    if (Rf_isFunction(val)) {
      return val;
    }
  }

  return R_NilValue; // Not found
}

// Do not use R_tryEval() here. It starts a new top level context, and the
// calling handlers do not get its warnings, for example for a partial
// argument match. GNU R does not catch an error of this match.call().
static SEXP eval_match_call(SEXP def, SEXP call, bool expand_dots) {
  SEXP quoted_call = PROTECT(Rf_lang2(Rf_install("quote"), call));
  SEXP match_call_expr;

  if (expand_dots) {
    match_call_expr = PROTECT(Rf_lang3(Rf_install("match.call"), def, quoted_call));
  } else {
    match_call_expr = PROTECT(Rf_lang4(Rf_install("match.call"), def, quoted_call, R_FalseValue));
  }

  SEXP matched_call = Rf_eval(match_call_expr, R_BaseEnv);

  UNPROTECT(2);
  return matched_call;
}

// data is { def, call }.
static SEXP check_call_match(void *data) {
  SEXP *dc = (SEXP *) data;
  SEXP quoted_call = PROTECT(Rf_lang2(Rf_install("quote"), dc[1]));
  SEXP expr = PROTECT(Rf_lang3(Rf_install("match.call"), dc[0], quoted_call));
  Rf_eval(expr, R_BaseEnv);
  UNPROTECT(2);
  return R_NilValue;
}

// R_tryEval writes the error message to the console. GNU R does not.
static SEXP check_call_error(SEXP cond, void *data) {
  (void) data;
  SEXP expr = PROTECT(Rf_lang2(Rf_install("conditionMessage"), cond));
  SEXP msg = Rf_eval(expr, R_BaseEnv);
  UNPROTECT(1);
  return msg;
}

// Returns true if match.call(def, call) cannot fail: each tag of the call is
// the name of a different formal or goes to `...`, and each positional
// argument has a formal or `...`. A false value does not tell that
// match.call() fails. The call has no `...` argument. The check prevents a
// tryCatch() for each call.
static bool call_args_match(SEXP def, SEXP call) {
  bool has_dots = false;
  int nformals = 0;
  SEQ_ALONG(f, R_ClosureFormals(def)) {
    if (TAG(f) == R_DotsSymbol) has_dots = true;
    nformals++;
  }

  int ntagged = 0, nuntagged = 0;
  SEQ_ALONG(a, CDR(call)) {
    SEXP tag = TAG(a);
    if (tag == R_NilValue) {
      nuntagged++;
      continue;
    }
    if (tag == R_DotsSymbol) return false;

    bool is_formal = false;
    SEQ_ALONG(f, R_ClosureFormals(def)) {
      if (TAG(f) == tag) {
        is_formal = true;
        break;
      }
    }
    // A tag that is not a formal goes to `...`. But R can match it partially
    // to a formal before `...`, and this match can fail.
    if (!is_formal) {
      const char *t = CHAR(PRINTNAME(tag));
      if (!has_dots || t[0] == '\0') return false;
      size_t tlen = strlen(t);
      SEQ_ALONG(f, R_ClosureFormals(def)) {
        if (TAG(f) == R_DotsSymbol) break;
        if (strncmp(CHAR(PRINTNAME(TAG(f))), t, tlen) == 0) return false;
      }
    }

    for (SEXP b = CDR(call); b != a; b = CDR(b))
      if (TAG(b) == tag) return false;
    ntagged++;
  }

  return has_dots || nuntagged <= nformals - ntagged;
}

// Works as checkCall of GNU R. If match.call() fails and emsg is not NULL,
// *emsg is the note of GNU R. Otherwise *emsg is NULL.
bool check_call(SEXP def, SEXP call, const char **emsg) {

  int type = TYPEOF(def);
  int n_protect = 0;

  if (emsg) *emsg = NULL;

  // GNU R calls args() first, but the result is the same. args() is slow.
  SEQ_ALONG(runner, CDR(call)) {
    if (CAR(runner) == R_DotsSymbol)
      return false;
  }

  if (type == BUILTINSXP || type == SPECIALSXP) {
    SEXP args_call = PROTECT(Rf_lang2(Rf_install("args"), def));
    def = PROTECT(Rf_eval(args_call, R_BaseEnv));
    n_protect += 2;
  }

  if (def == R_NilValue || TYPEOF(def) != CLOSXP) {
    UNPROTECT(n_protect);
    return false;
  }

  if (call_args_match(def, call)) {
    UNPROTECT(n_protect);
    return true;
  }

  SEXP data[2] = { def, call };
  SEXP err = PROTECT(R_tryCatchError(check_call_match, data, check_call_error, NULL));
  n_protect++;

  if (err == R_NilValue) {
    UNPROTECT(n_protect);
    return true;
  }

  if (emsg) {
    SEXP quoted_call = PROTECT(Rf_lang2(Rf_install("quote"), call));
    SEXP width = PROTECT(Rf_ScalarInteger(20));
    SEXP dexpr = PROTECT(Rf_lang3(Rf_install("deparse"), quoted_call, width));
    SEXP dcall = PROTECT(Rf_eval(dexpr, R_BaseEnv));
    n_protect += 4;

    const char *c = CHAR(STRING_ELT(dcall, 0));
    const char *m = CHAR(STRING_ELT(err, 0));
    const char *fmt = "possible error in '%s': %s";
    size_t len = strlen(fmt) + strlen(c) + strlen(m) + 1;
    char *msg = R_alloc(len, sizeof(char));
    snprintf(msg, len, fmt, c, m);
    *emsg = msg;
  }

  UNPROTECT(n_protect);
  return false;
}

bool is_ddsym(SEXP sym) {

  if (TYPEOF(sym) != SYMSXP)
    return false;

  const char *name = CHAR(PRINTNAME(sym));

  if (name[0] != '.' || name[1] != '.')
    return false;

  if (name[2] == '\0')
    return false;

  for (int i = 2; name[i] != '\0'; i++) {
    if (!isdigit((unsigned char) name[i])) {
      return false;
    }
  }

  return true;
}

bool find_var(SEXP var, CompilerContext *cntxt) {

  CompilerEnv *cenv = cntxt->env;
  VarInfo var_info = find_cenv_var(var, cenv);

  return var_info.found;
}

bool find_loc_var(SEXP var, CompilerContext *cntxt) {

  CompilerEnv *cenv = cntxt->env;
  VarInfo var_info = find_cenv_var(var, cenv);

  if (!var_info.found)
    return false;
  if (var_info.defining_frame != NULL)
    return true;

  // As in makeCenv() of GNU R, the frames below topenv() are local. Do this
  // test here and not in find_cenv_var(), because that function is hot.
  for (SEXP env = cenv->r_env; env != cenv->top_env && env != R_EmptyEnv && env != R_NilValue;
       env = R_ParentEnv(env)) {
    if (env == var_info.env)
      return true;
  }
  return false;
}

VarInfo find_cenv_var(SEXP var, CompilerEnv *cenv) {

  VarInfo info = { NULL, R_NilValue, false };
  const char *var_name = CHAR(PRINTNAME(var));
  EnvFrame *current = cenv->top_frame;

  // add_local() and extract_names() put only the PRINTNAME of a symbol in a
  // frame. Two symbols do not have the same PRINTNAME. Thus a comparison of
  // the pointers is sufficient.
  while (current != NULL) {
    if (current->extra_vars.count != 0) {
      for (int i = 0; i < current->extra_vars.count; i++) {
        if (var_name == current->extra_vars.vars[i]) {
          // As in GNU R, the bottom frame is the frame of r_env, for the
          // variables of the top level code of compile() and cmpfile().
          if (current->parent == NULL) {
            info.env = cenv->r_env;
          } else {
            info.defining_frame = current;
            info.env = R_NilValue;
          }
          info.found = true;
          return info;
        }
      }
    }
    current = current->parent;
  }

  // Do not get the value here, as findCenvVar() of GNU R does not.
  // R_getVarEx() can force a promise or call an active binding, thus it can
  // run code of the user.
  SEXP env = cenv->r_env;
  while (env != R_NilValue && env != R_EmptyEnv) {
    if (R_existsVarInFrame(env, var)) {
      info.defining_frame = NULL;
      info.env = env;
      info.found = true;
      return info;
    }
    env = R_ParentEnv(env);
  }

  return info;  // Not found
}
// Returns the symbol of the variable that the assignment var changes.
SEXP get_assigned_var(SEXP var, CompilerContext *cntxt) {

  SEXP v = CADR(var);

  if (v == R_MissingArg) {
    Loc nloc = { true, R_NilValue, R_NilValue };
    cntxt_stop(format_bad_assignment_msg(var), cntxt, nloc);
    return NULL;
  }

  // Handle strings and symbols. GNU R makes the name with as.name() or
  // assign(), which translate the string to the native encoding.
  if (TYPEOF(v) == SYMSXP)
    return v;
  else if (TYPEOF(v) == STRSXP && Rf_length(v) > 0)
    return Rf_install(Rf_translateChar(STRING_ELT(v, 0)));
  else if (TYPEOF(v) == CHARSXP)
    return Rf_install(CHAR(v));
  else {
    // Handle complex assignments names(x) <- 1
    while (TYPEOF(v) == LANGSXP) {
      if (Rf_length(v) < 2) {
        Loc nloc = { true, R_NilValue, R_NilValue };
        cntxt_stop(format_bad_assignment_msg(var), cntxt, nloc);
      }
      v = CADR(v);
      if (v == R_MissingArg) {
        Loc nloc = { true, R_NilValue, R_NilValue };
        cntxt_stop(format_bad_assignment_msg(var), cntxt, nloc);
      }
    }

    if (TYPEOF(v) != SYMSXP) {
      Loc nloc = { true, R_NilValue, R_NilValue };
      cntxt_stop(format_bad_assignment_msg(var), cntxt, nloc);
    }

    return v;
  }
}

static NamesList union_sets(Arena *arena, NamesList a, NamesList b) {

  /* NOTE: Inefficient linear structure, O(a*b) dedup.
   * Worth looking into in the future 
   */
  if (a.count == 0) return b;
  if (b.count == 0) return a;

  int len_a = a.count;
  int len_b = b.count;
  int max_len = len_a + len_b;

  const char **buffer = (const char **) arena_alloc(arena, max_len, sizeof(const char *));
  int count = 0;

  for (int i = 0; i < len_a; i++) {
    buffer[count++] = a.vars[i];
  }

  for (int i = 0; i < len_b; i++) {
    const char *val_b = b.vars[i];
    bool found = false;

    for (int j = 0; j < len_a; j++) {
      if (buffer[j] == val_b) {
        found = true;
        break;
      }
    }

    if (!found) {
      buffer[count++] = val_b;
    }
  }

  NamesList ret;
  ret.count = count;
  ret.vars = buffer;

  return ret;
}

static bool names_contain(NamesList names, const char *name) {
  for (int i = 0; i < names.count; i++)
    if (strcmp(names.vars[i], name) == 0) return true;
  return false;
}

// Adds the PRINTNAME of sym to vars. union_sets() compares the pointers.
static void add_local(Arena *arena, NamesList *vars, SEXP sym) {
  const char *v = CHAR(PRINTNAME(sym));
  // If vars has the name, union_sets() only makes a copy of vars. The arena
  // does not release a block, thus do not make this copy.
  for (int i = 0; i < vars->count; i++)
    if (vars->vars[i] == v) return;
  NamesList one = { (const char **) arena_alloc(arena, 1, sizeof(const char *)), 1 };
  one.vars[0] = v;
  *vars = union_sets(arena, *vars, one);
}

// Works as findLocals1 of GNU R. The search of a call to a function in
// shadowed includes its arguments. Otherwise, the search does not include
// the arguments of quote(), expression() and local(). If the result depends
// on shadowed, or if the search gives a warning, sets *uses_shadowed to true.
static void find_locals1(SEXP e, NamesList shadowed, CompilerContext *cntxt, NamesList *vars,
                         bool *uses_shadowed) {

  if (TYPEOF(e) != LANGSXP) return;

  SEXP fun = CAR(e);
  const char *v = NULL;
  if (TYPEOF(fun) == SYMSXP)
    v = CHAR(PRINTNAME(fun));
  else if (TYPEOF(fun) == STRSXP && XLENGTH(fun) == 1)
    v = CHAR(STRING_ELT(fun, 0));

  if (v == NULL) {
    SEQ_ALONG(a, e)
    find_locals1(CAR(a), shadowed, cntxt, vars, uses_shadowed);
    return;
  }

  SEXP args = CDR(e);

  if (strcmp(v, "<-") == 0 || strcmp(v, "=") == 0) {
    // GNU R gives all the strings of a string target to assign(). assign()
    // warns in each pass of findLocalsList(). Thus do all the passes of GNU R.
    SEXP target = CADR(e);
    if (TYPEOF(target) == STRSXP && XLENGTH(target) != 1) {
      // The call of these conditions in GNU R is the call in addVar().
      SEXP one = PROTECT(Rf_ScalarReal(1));
      SEXP call = PROTECT(Rf_lang4(Rf_install("assign"), Rf_install("v"), one,
                                   Rf_install("vars")));
      SET_TAG(CDR(CDDR(call)), Rf_install("envir"));
      if (XLENGTH(target) == 0)
        Rf_errorcall(call, "invalid first argument");
      Rf_warningcall(call, "only the first element is used as variable name");
      UNPROTECT(2); // one, call
      *uses_shadowed = true;
    }
    add_local(cntxt->arena, vars, get_assigned_var(e, cntxt));
  } else if (strcmp(v, "for") == 0) {
    if (TYPEOF(CADR(e)) == SYMSXP) add_local(cntxt->arena, vars, CADR(e));
    args = CDDR(e);
  } else if (strcmp(v, "delayedAssign") == 0 || strcmp(v, "assign") == 0) {
    // GNU R does not search the arguments of other calls to these functions.
    SEXP name = CADR(e);
    if (Rf_length(e) != 3 || TYPEOF(name) != STRSXP || XLENGTH(name) != 1) return;
    add_local(cntxt->arena, vars, Rf_install(Rf_translateChar(STRING_ELT(name, 0))));
    args = CDDR(e);
  } else if (strcmp(v, "function") == 0 || strcmp(v, "~") == 0) {
    return;
  } else if (strcmp(v, "local") == 0) {
    *uses_shadowed = true;
    if (!names_contain(shadowed, v) && Rf_length(e) == 2) return;
  } else if (strcmp(v, "quote") == 0 || strcmp(v, "expression") == 0) {
    *uses_shadowed = true;
    if (!names_contain(shadowed, v)) return;
  }

  SEQ_ALONG(a, args)
  find_locals1(CAR(a), shadowed, cntxt, vars, uses_shadowed);
}

// Works as findLocalsList of GNU R. Returns the variables that the elements
// of elist (a pairlist or an expression vector) and e can assign.
NamesList find_locals_list(SEXP elist, SEXP e, CompilerContext *cntxt) {

  const char *initial[] = { "expression", "local", "quote" };
  SEXP initial_syms[] = { ExpressionSymbol, LocalSymbol, R_QuoteSymbol };
  NamesList shadowed = { (const char **) arena_alloc(cntxt->arena, 3, sizeof(const char *)), 0 };
  NamesList sf = { (const char **) arena_alloc(cntxt->arena, 3, sizeof(const char *)), 3 };
  for (int i = 0; i < 3; i++) {
    sf.vars[i] = initial[i];
    if (!is_base_var(initial_syms[i], cntxt))
      shadowed.vars[shadowed.count++] = initial[i];
  }

  while (true) {
    NamesList vals = { NULL, 0 };
    bool uses_sf = false;
    if (TYPEOF(elist) == EXPRSXP) {
      for (R_xlen_t i = 0; i < XLENGTH(elist); i++)
        find_locals1(VECTOR_ELT(elist, i), sf, cntxt, &vals, &uses_sf);
    } else {
      SEQ_ALONG(a, elist)
      find_locals1(CAR(a), sf, cntxt, &vals, &uses_sf);
    }
    find_locals1(e, sf, cntxt, &vals, &uses_sf);

    // sf <- unique(c(shadowed, sf[sf %in% vals]))
    NamesList next = { (const char **) arena_alloc(cntxt->arena, 3, sizeof(const char *)), 0 };
    for (int i = 0; i < shadowed.count; i++)
      next.vars[next.count++] = shadowed.vars[i];
    for (int i = 0; i < sf.count; i++)
      if (names_contain(vals, sf.vars[i]) && !names_contain(next, sf.vars[i]))
        next.vars[next.count++] = sf.vars[i];

    // If vals does not depend on sf, the next iterations give the same vals.
    if (next.count == sf.count || !uses_sf) {
      const char *special_syntax_funs[] = { "~", "<-", "=", "for", "function", NULL };
      NamesList rdsf = { (const char **) arena_alloc(cntxt->arena, vals.count + 1, sizeof(const char *)), 0 };
      for (int i = 0; i < vals.count; i++)
        if (is_in_c_set(vals.vars[i], special_syntax_funs))
          rdsf.vars[rdsf.count++] = vals.vars[i];
      if (rdsf.count > 0) {
        Loc nloc = { true, R_NilValue, R_NilValue };
        notify_assign_syntactic_fun(rdsf, cntxt, nloc);
      }
      return vals;
    }
    sf = next;
  }
}

void add_cenv_vars(Arena *arena, CompilerEnv *cenv, NamesList vars) {

  if (vars.count == 0) return;

  NamesList current_vars = cenv->top_frame->extra_vars;
  NamesList combined_vars = union_sets(arena, current_vars, vars);

  cenv->top_frame->extra_vars = combined_vars;
}


void add_cenv_frame(Arena *arena, CompilerEnv *cenv, NamesList vars) {

  EnvFrame *new_frame = (EnvFrame *) arena_alloc(arena, 1, sizeof(EnvFrame));

  NamesList nil = { NULL, 0 };

  new_frame->parent = cenv->top_frame;
  new_frame->extra_vars = nil; // Initialize to avoid garbage

  cenv->top_frame = new_frame;

  add_cenv_vars(arena, cenv, vars);
}

CompilerEnv *make_cenv(Arena *arena, SEXP env) {

  CompilerEnv *cenv = (CompilerEnv *) arena_alloc(arena, 1, sizeof(CompilerEnv));
  cenv->r_env = env;
  // frameTypes() of GNU R calls topenv(env). The default matchThisEnv of
  // topenv() is the option topLevelEnvironment. If env is a top level
  // environment, topenv() gives env for each value of the option. Thus get
  // the option only for a different env, because Rf_GetOption1() is slow.
  cenv->top_env = Rf_topenv(R_NilValue, env);
  if (cenv->top_env != env) {
    SEXP target = Rf_GetOption1(Rf_install("topLevelEnvironment"));
    if (TYPEOF(target) == ENVSXP)
      cenv->top_env = Rf_topenv(target, env);
  }

  cenv->top_frame = (EnvFrame *) arena_alloc(arena, 1, sizeof(EnvFrame));

  NamesList nil = { NULL, 0 };

  cenv->top_frame->parent = NULL;
  cenv->top_frame->extra_vars = nil;

  return cenv;
}

NamesList extract_names(Arena *arena, SEXP forms) {

  NamesList empty = { NULL, 0 };

  if (forms == R_NilValue || Rf_length(forms) == 0)
    return empty;

  NamesList vars = { (const char **) arena_alloc(arena, Rf_length(forms), sizeof(const char *)), Rf_length(forms) };

  int count = 0;
  SEQ_ALONG(iter, forms) {
    if (TAG(iter) != R_NilValue) {
      vars.vars[count] = CHAR(PRINTNAME(TAG(iter)));
      count++;
    }
  }

  vars.count = count;
  return vars;
}

CompilerEnv *make_fun_env(SEXP forms, SEXP body, CompilerContext *cntxt) {

  CompilerEnv *new_cenv = (CompilerEnv *) arena_alloc(cntxt->arena, 1, sizeof(CompilerEnv));
  new_cenv->top_frame = cntxt->env->top_frame;
  new_cenv->r_env = cntxt->env->r_env;
  new_cenv->top_env = cntxt->env->top_env;

  add_cenv_frame(cntxt->arena, new_cenv, extract_names(cntxt->arena, forms));

  // As in GNU R, the search for locals sees the frame of the formals.
  CompilerContext fun_cntxt = *cntxt;
  fun_cntxt.env = new_cenv;
  NamesList locals = find_locals_list(forms, body, &fun_cntxt);

  add_cenv_vars(cntxt->arena, new_cenv, locals);
  return new_cenv;
}

CompilerOptions extract_options(Arena *arena, SEXP optlist) {

  CompilerOptions ret;

  // Compiler defaults
  ret.optimize_level = 2;
  ret.suppress_all = true;
  ret.suppress_no_super_assign = false;
  ret.suppress_all_undef = false;
  ret.num_suppress_vars = 4;
  ret.suppress_undefined_vars = default_suppress_vars;

  if (optlist == R_NilValue || TYPEOF(optlist) != VECSXP) {
    return ret;
  }

  SEXP names = PROTECT(Rf_getAttrib(optlist, R_NamesSymbol));
  if (names == R_NilValue) {
    UNPROTECT(1); // names
    return ret;
  }

  const char *opt_names[4] = { "optimize", "suppressAll",
                               "suppressNoSuperAssignVar", "suppressUndefined" };

  SEXP opt_vals[4] = { R_NilValue, R_NilValue, R_NilValue, R_NilValue };

  int len = Rf_length(optlist);
  for (int i = 0; i < len; i++) {
    const char *key = CHAR(STRING_ELT(names, i));
    for (int j = 0; j < 4; j++) {
      if (strcmp(key, opt_names[j]) == 0) {
        opt_vals[j] = VECTOR_ELT(optlist, i);
        break;
      }
    }
  }

  // optimize
  if (opt_vals[0] != R_NilValue && Rf_isNumeric(opt_vals[0]))
    ret.optimize_level = Rf_asInteger(opt_vals[0]);

  // suppressAll
  if (opt_vals[1] != R_NilValue && Rf_isLogical(opt_vals[1]))
    ret.suppress_all = Rf_asLogical(opt_vals[1]);

  // suppressNoSuperAssignVar
  if (opt_vals[2] != R_NilValue && Rf_isLogical(opt_vals[2]))
    ret.suppress_no_super_assign = Rf_asLogical(opt_vals[2]);

  // suppressUndefined
  if (opt_vals[3] != R_NilValue) {
    if (Rf_isLogical(opt_vals[3])) {

      int val = Rf_asLogical(opt_vals[3]);

      if (val == 1) {
        ret.suppress_all_undef = true;
        ret.num_suppress_vars = 0;
        ret.suppress_undefined_vars = NULL;
      } else if (val == 0) {
        ret.suppress_all_undef = false;
        ret.num_suppress_vars = 0;
        ret.suppress_undefined_vars = NULL;
      }

    } else if (Rf_isString(opt_vals[3])) {
      ret.suppress_all_undef = false;
      int n = Rf_length(opt_vals[3]);
      ret.num_suppress_vars = n;

      if (n > 0) {
        ret.suppress_undefined_vars = (const char **) arena_alloc(arena, n, sizeof(const char *));
        for (int k = 0; k < n; k++) {
          ret.suppress_undefined_vars[k] = CHAR(STRING_ELT(opt_vals[3], k));
        }
      } else {
        ret.suppress_undefined_vars = NULL;
      }
    }
  }

  UNPROTECT(1); //names
  return ret;
}

CompilerContext *make_toplevel_ctx(Arena *arena, CompilerEnv *cenv, SEXP options) {

  CompilerContext *ctx = (CompilerContext *) arena_alloc(arena, 1, sizeof(CompilerContext));

  ctx->toplevel = true;
  ctx->tailcall = true;
  ctx->need_return_jmp = false;

  ctx->options = extract_options(arena, options);
  ctx->arena = arena;
  ctx->env = cenv;
  ctx->loop.null = true;
  ctx->call = R_NilValue;

  return ctx;
}

CompilerContext *make_function_ctx(CompilerContext *cntxt, CompilerEnv *fenv, SEXP forms, SEXP body) {

  CompilerEnv *env = fenv;
  CompilerContext *ncntxt = make_toplevel_ctx(cntxt->arena, env, R_NilValue);
  ncntxt->options = cntxt->options;

  return ncntxt;
}

CompilerContext *make_call_ctx(CompilerContext *cntxt, SEXP call) {

  CompilerContext *ncntxt = (CompilerContext *) arena_alloc(cntxt->arena, 1, sizeof(CompilerContext));

  *ncntxt = *cntxt;

  ncntxt->call = call;
  return ncntxt;
}

CompilerContext *make_non_tail_call_ctx(CompilerContext *cntxt) {

  CompilerContext *ncntxt = (CompilerContext *) arena_alloc(cntxt->arena, 1, sizeof(CompilerContext));

  *ncntxt = *cntxt;

  ncntxt->tailcall = false;
  return ncntxt;
}

CompilerContext *make_no_value_ctx(CompilerContext *cntxt) {

  CompilerContext *ncntxt = (CompilerContext *) arena_alloc(cntxt->arena, 1, sizeof(CompilerContext));

  *ncntxt = *cntxt;

  ncntxt->tailcall = false;
  return ncntxt;
}

CompilerContext *make_loop_ctx(CompilerContext *cntxt, int loop_label, int end_label) {

  CompilerContext *ncntxt = make_no_value_ctx(cntxt);

  ncntxt->loop.loop_label_id = loop_label;
  ncntxt->loop.end_label_id = end_label;
  ncntxt->loop.goto_ok = true;
  ncntxt->loop.null = false;

  return ncntxt;
}

CompilerContext *make_arg_ctx(CompilerContext *cntxt) {

  CompilerContext *ncntxt = (CompilerContext *) arena_alloc(cntxt->arena, 1, sizeof(CompilerContext));

  *ncntxt = *cntxt;

  ncntxt->tailcall = false;
  ncntxt->toplevel = false;

  if (!ncntxt->loop.null)
    ncntxt->loop.goto_ok = false;

  return ncntxt;
}

CompilerContext *make_promise_ctx(CompilerContext *cntxt) {

  CompilerContext *ncntxt = (CompilerContext *) arena_alloc(cntxt->arena, 1, sizeof(CompilerContext));

  *ncntxt = *cntxt;

  ncntxt->tailcall = true;
  ncntxt->toplevel = false;
  ncntxt->need_return_jmp = true;

  if (!ncntxt->loop.null)
    ncntxt->loop.goto_ok = false;

  return ncntxt;
}

CodeBuffer *make_code_buffer(Arena *arena, SEXP preseed, Loc loc) {

  CodeBuffer *cb = (CodeBuffer *) arena_alloc(arena, 1, sizeof(CodeBuffer));
  cb->arena = arena;

  cb->expr_tracking_on = true;
  cb->srcref_tracking_on = true;

  if (loc.is_null) {

    cb->current_expr = preseed;
    cb->current_srcref = get_expr_srcref(preseed);

  } else {

    cb->current_expr = loc.expr;
    cb->current_srcref = loc.srcref;
  }

  if (cb->current_srcref == R_NilValue)
    cb->srcref_tracking_on = false;

  cb->constant_pool_handle = Rf_allocVector(VECSXP, 1);
  PROTECT(cb->constant_pool_handle);

  // Most code objects are promises with few instructions and constants.
  // Thus the initial sizes here and in cb_putconst() are small.
  cb->code_capacity = 16;
  cb->code_count = 0;
  cb->code = (int *) arena_alloc(arena, cb->code_capacity, sizeof(int));

  cb->constant_pool = R_NilValue; // Constant pool is initialized on first insertion
  cb->const_count = 0;
  cb->expr_const_idx = -1;
  cb->srcref_const_idx = -1;
  for (int i = 0; i < RECENT_CONST_SLOTS; i++)
    cb->recent_const_idx[i] = -1;

  cb->switch_patches = NULL;
  cb->patch_tail = NULL;

  LabelTable lt;
  lt.capacity = 0;
  lt.labels_issued = 0;
  lt.table = NULL;

  cb->label_table = lt;

  cb->expr_buf = (int *) arena_alloc(arena, cb->code_capacity, sizeof(int));
  cb->srcref_buf = (int *) arena_alloc(arena, cb->code_capacity, sizeof(int));

  PUTCONST(preseed);

  UNPROTECT(1); // constant_pool_handle
  return cb;
}

void cmp_const(SEXP val, CodeBuffer *cb, CompilerContext *cntxt) {

  if (val == R_NilValue)
    PUTCODE(LDNULL_OP);
  else if (R_compute_identical(val, R_TrueValue, 0))
    PUTCODE(LDTRUE_OP);
  else if (R_compute_identical(val, R_FalseValue, 0))
    PUTCODE(LDFALSE_OP);
  else {
    int ci = PUTCONST(val);
    PUTCODE(LDCONST_OP, ci);
  }

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);
}

void cmp_sym(SEXP sym, CodeBuffer *cb, CompilerContext *cntxt, bool missing_ok) {

  if (sym == R_DotsSymbol) {
    notify_wrong_dots_use(sym, cntxt, cb_savecurloc(cb));
    PUTCODE(DOTSERR_OP);
    return;
  }

  if (is_ddsym(sym)) {
    // ..1 is correct if ... is a local variable, as in cmpSym of GNU R.
    if (!find_loc_var(R_DotsSymbol, cntxt)) {
      notify_wrong_dots_use(sym, cntxt, cb_savecurloc(cb));
    }

    int ci = PUTCONST(sym);

    if (missing_ok) {
      PUTCODE(DDVAL_MISSOK_OP);
    } else {
      PUTCODE(DDVAL_OP);
    }

    PUTCODE(ci);

    if (cntxt->tailcall)
      PUTCODE(RETURN_OP);

    return;
  }

  if (!find_var(sym, cntxt)) {
    notify_undef_var(sym, cntxt, cb_savecurloc(cb));
  }

  int poolref = PUTCONST(sym);

  if (missing_ok)
    PUTCODE(GETVAR_MISSOK_OP);
  else
    PUTCODE(GETVAR_OP);

  PUTCODE(poolref);

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);
}

void cmp_call(SEXP call, CodeBuffer *cb, CompilerContext *cntxt, bool inline_ok) {

  Loc saved = cb_savecurloc(cb);
  cb_setcurexpr(cb, call);

  // As make_call_ctx(), but on the stack. cmp_call() is the most frequent
  // caller, and the copy on the stack uses no memory of the arena.
  CompilerContext call_cntxt = *cntxt;
  call_cntxt.call = call;
  cntxt = &call_cntxt;
  SEXP fun = CAR(call);
  SEXP args = CDR(call);

  if (TYPEOF(fun) == SYMSXP) {

    if (!(inline_ok && try_inline(call, cb, cntxt))) {

      if (find_loc_var(fun, cntxt)) {
        notify_local_fun(fun, cntxt, cb_savecurloc(cb));
      } else {

        // The value of an active binding has no other reference.
        SEXP def = PROTECT(find_fun_def(fun, cntxt));
        if (def == R_NilValue) {
          notify_undef_fun(fun, cntxt, cb_savecurloc(cb));
        } else {
          const char *emsg;
          check_call(def, call, &emsg);
          if (emsg) notify_bad_call(emsg, cntxt, cb_savecurloc(cb));
        }
        UNPROTECT(1); // def
      }

      cmp_call_sym_fun(fun, args, call, cb, cntxt);
    }

  } else {

    // From GNU-R compiler: Hack for handling break() and next() calls
    if (TYPEOF(fun) == LANGSXP && TYPEOF(CAR(fun)) == SYMSXP) {
      const char *ch = CHAR(PRINTNAME(CAR(fun)));
      if ((strcmp(ch, "break") == 0) || (strcmp(ch, "next") == 0)) {
        cmp(fun, cb, cntxt, false, true);
        return;
      }
    }

    cmp_call_expr_fun(fun, args, call, cb, cntxt);
  }

  cb_restorecurloc(cb, saved);
}

void cmp_call_sym_fun(SEXP fun, SEXP args, SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  const char *maybe_NSE_symbols[] = { "bquote", NULL };

  int ci = PUTCONST(fun);
  PUTCODE(GETFUN_OP, ci);

  bool nse = is_in_c_set(CHAR(PRINTNAME(fun)), maybe_NSE_symbols);

  cmp_call_args(args, cb, cntxt, nse);

  ci = PUTCONST(call);
  PUTCODE(CALL_OP, ci);

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);
}

void cmp_call_expr_fun(SEXP fun, SEXP args, SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
  cmp(fun, cb, ncntxt, false, true);
  PUTCODE(CHECKFUN_OP);
  bool nse = false;

  cmp_call_args(args, cb, cntxt, nse);
  int ci = PUTCONST(call);
  PUTCODE(CALL_OP, ci);

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);
}

void cmp_call_args(SEXP args, CodeBuffer *cb, CompilerContext *cntxt, bool nse) {

  CompilerContext *pnctxt = make_promise_ctx(cntxt);

  while (args != R_NilValue) {

    SEXP a = CAR(args);
    SEXP n = TAG(args);

    if (a == R_MissingArg) {
      PUTCODE(DOMISSING_OP);
      cmp_tag(n, cb);

      args = CDR(args);
      continue;
    }

    if ((TYPEOF(a) == SYMSXP) && (a == R_DotsSymbol)) {

      if (!find_loc_var(R_DotsSymbol, cntxt)) {
        notify_wrong_dots_use(a, cntxt, cb_savecurloc(cb));
      }

      PUTCODE(DODOTS_OP);

      args = CDR(args);
      continue;
    }

    if (TYPEOF(a) == BCODESXP) {
      cntxt_stop("cannot compile byte code literals in code", cntxt, cb_savecurloc(cb));
    }

    if (TYPEOF(a) == PROMSXP) {
      cntxt_stop("cannot compile promise literals in code", cntxt, cb_savecurloc(cb));
    }


    if (TYPEOF(a) == SYMSXP || TYPEOF(a) == LANGSXP) {
      int ci;
      if (nse)
        ci = PUTCONST(a);
      else {
        SEXP c = PROTECT(gen_code(a, pnctxt, cb_savecurloc(cb)));
        ci = PUTCONST(c);
        UNPROTECT(1); //c
      }

      PUTCODE(MAKEPROM_OP, ci);

    } else {
      cmp_const_arg(a, cb, pnctxt);
    }

    cmp_tag(n, cb);

    args = CDR(args);
  }
}

void cmp_tag(SEXP tag, CodeBuffer *cb) {

  if (tag == R_NilValue || tag == R_MissingArg)
    return;

  const char *name_str = CHAR(PRINTNAME(tag));

  if (name_str[0] == '\0')
    return;

  int ci = PUTCONST(tag);
  PUTCODE(SETTAG_OP, ci);
}

void cmp_const_arg(SEXP a, CodeBuffer *cb, CompilerContext *cntxt) {

  if (a == R_NilValue)
    PUTCODE(PUSHNULLARG_OP);
  else if (R_compute_identical(a, R_TrueValue, 0))
    PUTCODE(PUSHTRUEARG_OP);
  else if (R_compute_identical(a, R_FalseValue, 0))
    PUTCODE(PUSHFALSEARG_OP);
  else {
    int ci = PUTCONST(a);
    PUTCODE(PUSHCONSTARG_OP, ci);
  }
}

/*
 * cb_putconst with a one-entry cache. If the cached pool slot holds the same
 * object, cb_putconst returns that index: the pool only grows, and no earlier
 * entry is identical to an entry.
 */
static int cb_putconst_cached(CodeBuffer *cb, SEXP item, int *cache) {

  if (*cache >= 0 && cb->const_items[*cache] == item)
    return *cache;

  *cache = cb_putconst(cb, item);
  return *cache;
}

void cb_putcode(CodeBuffer *cb, ...) {

  va_list args;
  va_start(args, cb);

  int srcrefpatchstart = cb->code_count;

  while (1) {
    int opcode = va_arg(args, int);

    if (opcode == END_OPCODES)
      break;

    // Resize - doubling strat.
    if (cb->code_count >= cb->code_capacity) {

      cb->code_capacity *= 2;

      /*
       * NOTE: ugly duplicate code, all doubling allocations
       * could get a helper function probably
      */
      int *new_code = (int *) arena_alloc(cb->arena, cb->code_capacity, sizeof(int));
      memcpy(new_code, cb->code, (cb->code_capacity / 2) * sizeof(int));
      cb->code = new_code;

      int *new_expr_buf = (int *) arena_alloc(cb->arena, cb->code_capacity, sizeof(int));
      memcpy(new_expr_buf, cb->expr_buf, (cb->code_capacity / 2) * sizeof(int));
      cb->expr_buf = new_expr_buf;

      int *new_srcref_buf = (int *) arena_alloc(cb->arena, cb->code_capacity, sizeof(int));
      memcpy(new_srcref_buf, cb->srcref_buf, (cb->code_capacity / 2) * sizeof(int));
      cb->srcref_buf = new_srcref_buf;
    }

    cb->code[cb->code_count] = opcode;
    cb->code_count += 1;
  }

  va_end(args);

  int srcrefpatchend = cb->code_count;

  int expression_idx = cb->expr_tracking_on ? cb_putconst_cached(cb, cb->current_expr, &cb->expr_const_idx) : 0;
  int srcref_idx = cb->srcref_tracking_on ? cb_putconst_cached(cb, cb->current_srcref, &cb->srcref_const_idx) : 0;

  for (int i = srcrefpatchstart; i < srcrefpatchend; i++) {

    if (cb->expr_tracking_on) {
      cb->expr_buf[i] = expression_idx;
    }

    if (cb->srcref_tracking_on) {
      if (cb->current_srcref != R_NilValue) {
        cb->srcref_buf[i] = srcref_idx;
      } else {
        cb->srcref_buf[i] = -1; // No srcref
      }
    }
  }
}

/*
 * Constant pool optimization.
 *
 * R do_putconst returns the index of the first pool entry that is identical to
 * the constant. If no entry is identical, do_putconst adds the constant at the
 * end. This search is linear, thus the compile time of a function is
 * quadratic in the size of its pool.
 *
 * Three faster methods give the same index as the linear search:
 *  - cb_putconst_cached keeps the last index of current_expr and of
 *    current_srcref. cb_putcode puts these two items after each instruction.
 *    If the pool entry at that index is the same object as the item, the
 *    index is correct, because no entry before it is identical to it.
 *  - cb_putconst keeps the index of each recent item in recent_const_idx, at
 *    a slot that the address of the item selects. If the pool entry at that
 *    index is the same object as the item, the index is correct, for the
 *    same reason. The compiler puts many items again, for example the
 *    current expression after the compile of a subexpression. For these
 *    items, this test is much faster than cp_hash.
 *  - cb_putconst hashes the constant pool indices keeping the candidates in a
 *    hash table. const_hash keeps the hash of each pool entry. const_table
 *    keeps the pool indices, with linear probing.
 */
static void cb_const_table_resize(CodeBuffer *cb, int size) {

  cb->const_table = (int *) arena_alloc(cb->arena, size, sizeof(int));
  cb->const_table_size = size;

  for (int i = 0; i < size; i++)
    cb->const_table[i] = -1;

  for (int j = 0; j < cb->const_count; j++) {
    int i = cb->const_hash[j] & (size - 1);
    while (cb->const_table[i] >= 0)
      i = (i + 1) & (size - 1);
    cb->const_table[i] = j;
  }
}

int cb_putconst(CodeBuffer *cb, SEXP item) {

  // Initialize constant pool if it doesn't exist
  if (cb->constant_pool == R_NilValue) {
    cb->const_capacity = 8;
    cb->const_count = 0;

    cb->constant_pool = PROTECT(Rf_allocVector(VECSXP, cb->const_capacity));

    // See resizing for comment
    SET_VECTOR_ELT(cb->constant_pool_handle, 0, cb->constant_pool);

    UNPROTECT(1);

    cb->const_hash = (unsigned int *) arena_alloc(cb->arena, cb->const_capacity, sizeof(unsigned int));
    cb->const_items = (SEXP *) arena_alloc(cb->arena, cb->const_capacity, sizeof(SEXP));
    cb_const_table_resize(cb, 2 * cb->const_capacity);
  }

  int *recent = &cb->recent_const_idx[((uintptr_t) item >> 4) & (RECENT_CONST_SLOTS - 1)];
  if (*recent >= 0 && cb->const_items[*recent] == item)
    return *recent;

  /*
   * Find the entry with the lowest index that is identical to item. This is
   * the same entry that do_putconst in GNU R finds.
   *
   * All entries with the same hash have the same home slot. The table never
   * removes an entry, and it adds the entries in the order of their index
   * (also in cb_const_table_resize). Thus each entry is after the entries
   * with the same hash and a lower index. The first identical entry that the
   * probe finds has the lowest index.
   */
  unsigned int h = cp_hash(item);
  int mask = cb->const_table_size - 1;

  // probe the hash table, looking for item with hash h
  for (int i = h & mask; cb->const_table[i] >= 0; i = (i + 1) & mask) {
    int j = cb->const_table[i];

    if (cb->const_hash[j] != h)
      continue;

    SEXP compare = cb->const_items[j];

    // 16 - take closure environments into account, same as do_putconst in internals
    if (item == compare || R_compute_identical(item, compare, 16)) {
      *recent = j;
      return j;
    }
  }

  // Resize constant pool if full
  if (cb->const_count == cb->const_capacity) {

    int new_cap = cb->const_capacity * 2;
    SEXP new_pool = Rf_allocVector(VECSXP, new_cap);
    PROTECT(new_pool);

    // Copy existing items to the new pool
    for (int i = 0; i < cb->const_count; i++) {
      SET_VECTOR_ELT(new_pool, i, cb->const_items[i]);
    }

    // make sure GC does not eat the new pool
    SET_VECTOR_ELT(cb->constant_pool_handle, 0, new_pool);

    cb->constant_pool = new_pool;
    cb->const_capacity = new_cap;
    UNPROTECT(1); // new_pool

    unsigned int *new_hash = (unsigned int *) arena_alloc(cb->arena, new_cap, sizeof(unsigned int));
    memcpy(new_hash, cb->const_hash, cb->const_count * sizeof(unsigned int));
    cb->const_hash = new_hash;

    SEXP *new_items = (SEXP *) arena_alloc(cb->arena, new_cap, sizeof(SEXP));
    memcpy(new_items, cb->const_items, cb->const_count * sizeof(SEXP));
    cb->const_items = new_items;
  }

  // constant_pool protects the item. const_items only copies the pointer.
  SET_VECTOR_ELT(cb->constant_pool, cb->const_count, item);
  cb->const_items[cb->const_count] = item;
  int new_idx = cb->const_count;
  cb->const_hash[new_idx] = h;
  cb->const_count++;

  // Keep the hash table at most half full
  if (2 * cb->const_count > cb->const_table_size) {
    cb_const_table_resize(cb, 2 * cb->const_table_size);
  } else {
    int i = h & mask;
    while (cb->const_table[i] >= 0)
      i = (i + 1) & mask;
    cb->const_table[i] = new_idx;
  }

  *recent = new_idx;
  return new_idx;
}

// Stops with the error of GNU R for a call to the empty symbol. GNU R stops
// at typeof(fun) in mayCallBrowser(). The condition has the call of
// mayCallBrowser() at the place in the R code of GNU R, for example
// "mayCallBrowser(a, cntxt)". The call and the class can change with the R
// version.
static void stop_missing_fun(const char *gnur_call) {
  SEXP text = PROTECT(Rf_mkString(gnur_call));
  SEXP call = PROTECT(Rf_eval(PROTECT(Rf_lang2(Rf_install("str2lang"), text)), R_BaseEnv));
  // R 4.7.0 adds the field name, the symbol of the missing argument
  int n = RDEVEL_COMPILER ? 3 : 2;
  SEXP cond = PROTECT(Rf_allocVector(VECSXP, n));
  SET_VECTOR_ELT(cond, 0, Rf_mkString("argument \"fun\" is missing, with no default"));
  SET_VECTOR_ELT(cond, 1, call);
  SEXP names = PROTECT(Rf_allocVector(STRSXP, n));
  SET_STRING_ELT(names, 0, Rf_mkChar("message"));
  SET_STRING_ELT(names, 1, Rf_mkChar("call"));
  if (n == 3) {
    SET_VECTOR_ELT(cond, 2, Rf_install("fun"));
    SET_STRING_ELT(names, 2, Rf_mkChar("name"));
  }
  Rf_setAttrib(cond, R_NamesSymbol, names);
  SEXP class = PROTECT(Rf_allocVector(STRSXP, 4));
  SET_STRING_ELT(class, 0, Rf_mkChar("getvarError"));
  SET_STRING_ELT(class, 1, Rf_mkChar("missingArgError"));
  SET_STRING_ELT(class, 2, Rf_mkChar("error"));
  SET_STRING_ELT(class, 3, Rf_mkChar("condition"));
  Rf_setAttrib(cond, R_ClassSymbol, class);
  Rf_eval(PROTECT(Rf_lang2(Rf_install("stop"), cond)), R_BaseEnv);
  UNPROTECT(7);
}

bool may_call_browser(SEXP expr, CompilerContext *cntxt, const char *gnur_call) {

  if (TYPEOF(expr) == LANGSXP) {

    SEXP fun = CAR(expr);

    if (fun == R_MissingArg)
      stop_missing_fun(gnur_call);

    if (TYPEOF(fun) == SYMSXP) {

      const char *fname = CHAR(PRINTNAME(fun));

      if (strcmp(fname, "browser") == 0) {
        return true;
      } else if ((strcmp(fname, "function") == 0) && is_base_var(fun, cntxt)) {
        return false;
      } else {
        return may_call_browser_list(CDR(expr), cntxt);
      }

    } else {
      return may_call_browser_list(expr, cntxt);
    }
  } else {
    return false;
  }
}

bool may_call_browser_list(SEXP exprlist, CompilerContext *cntxt) {

  SEXP node = exprlist;
  while (node != R_NilValue) {

    SEXP expr = CAR(node);

    if ((expr != R_MissingArg) && may_call_browser(expr, cntxt, "mayCallBrowser(a, cntxt)"))
      return true;

    node = CDR(node);
  }

  return false;
}

void cmp(SEXP e, CodeBuffer *cb, CompilerContext *cntxt, bool missing_ok, bool setloc) {

  Loc sloc;

  if (setloc) {
    sloc = cb_savecurloc(cb);
    cb_setcurexpr(cb, e);
  }

  Folded ce = constant_fold(e, cntxt, cb_savecurloc(cb));

  if (!ce.folded) {

    SEXPTYPE type = TYPEOF(e);
    switch (type) {
      case LANGSXP:
        cmp_call(e, cb, cntxt, true);
        break;

      case SYMSXP:
        cmp_sym(e, cb, cntxt, missing_ok);
        break;

      case BCODESXP:
        cntxt_stop("cannot compile byte code literals in code", cntxt, cb_savecurloc(cb));
        break;

      case PROMSXP:
        cntxt_stop("cannot compile promise literals in code", cntxt, cb_savecurloc(cb));
        break;

      default:
        cmp_const(e, cb, cntxt);
        break;
    }

  } else {
    PROTECT(ce.value);
    cmp_const(ce.value, cb, cntxt);
    UNPROTECT(1); //ce.value
  }

  if (setloc)
    cb_restorecurloc(cb, sloc);
}

SEXP cmpfun(SEXP f, SEXP compiler_options) {

  SEXPTYPE type = TYPEOF(f);

  switch (type) {
    case CLOSXP: {

      Arena arena = { NULL, 0 };
      CompilerEnv *cenv = make_cenv(&arena, R_ClosureEnv(f));
      CompilerContext *cntxt = make_toplevel_ctx(&arena, cenv, compiler_options);
      CompilerEnv *fenv = make_fun_env(R_ClosureFormals(f), R_ClosureExpr(f), cntxt);
      CompilerContext *ncntxt =
          make_function_ctx(cntxt, fenv, R_ClosureFormals(f), R_ClosureExpr(f));

      if (may_call_browser(R_ClosureExpr(f), ncntxt, "mayCallBrowser(body(f), ncntxt)")) {
        return f;
      }

      bool is_block = false;
      if (TYPEOF(R_ClosureExpr(f)) == LANGSXP) {
        SEXP sym = CAR(R_ClosureExpr(f));
        if (TYPEOF(sym) == SYMSXP) {
          const char *name = CHAR(PRINTNAME(sym));
          if (strcmp(name, "{") == 0) {
            is_block = true;
          }
        }
      }

      Loc loc;
      loc.is_null = false;

      if (!is_block) {
        loc.expr = R_ClosureExpr(f);
        loc.srcref = get_expr_srcref(f);
      } else
        loc.is_null = true;

      SEXP b = PROTECT(gen_code(R_ClosureExpr(f), ncntxt, loc));
      SEXP val = PROTECT(R_mkClosure(R_ClosureFormals(f), b, R_ClosureEnv(f)));

      DUPLICATE_ATTRIB(val, f);

      if (Rf_isS4(f)) {
        val = Rf_asS4(val, true, 0);
      }

      UNPROTECT(2);  // b, val

      return val;
    }
    case BUILTINSXP:
    case SPECIALSXP:
      return f;

    default:
      Rf_error("Argument must be a closure, builtin, or special function");
  }
}

SEXP gen_code(SEXP e, CompilerContext *cntxt, Loc loc) {

  CodeBuffer *cb = make_code_buffer(cntxt->arena, e, loc);
  PROTECT(cb->constant_pool_handle); // Protect constant pool handle

  cmp(e, cb, cntxt, false, false);

  SEXP result = PROTECT(code_buf_code(cb, cntxt));

  UNPROTECT(2); // constant_pool_handle, result
  return result;
}

SEXP code_buf_code(CodeBuffer *cb, CompilerContext *cntxt) {

  cb_patchlabels(cb);

  if (cb->expr_tracking_on) {

    SEXP expr_vec = PROTECT(Rf_allocVector(INTSXP, cb->code_count + 1));
    int *expr_ptr = INTEGER(expr_vec);

    expr_ptr[0] = NA_INTEGER;

    for (int i = 0; i < cb->code_count; i++)
      expr_ptr[i + 1] = cb->expr_buf[i];

    Rf_setAttrib(expr_vec, R_ClassSymbol, Rf_mkString("expressionsIndex"));

    PUTCONST(expr_vec);
    UNPROTECT(1); // expr_vec
  }

  if (cb->srcref_tracking_on) {

    SEXP srcref_vec = PROTECT(Rf_allocVector(INTSXP, cb->code_count + 1));
    int *srcref_ptr = INTEGER(srcref_vec);

    srcref_ptr[0] = NA_INTEGER;

    for (int i = 0; i < cb->code_count; i++)
      srcref_ptr[i + 1] = cb->srcref_buf[i];

    Rf_setAttrib(srcref_vec, R_ClassSymbol, Rf_mkString("srcrefsIndex"));
    PUTCONST(srcref_vec);

    UNPROTECT(1); // srcref_vec
  }

  SEXP code_vec = PROTECT(Rf_allocVector(INTSXP, cb->code_count + 1));

  // Put bytecode version as first instruction
  INTEGER(code_vec)[0] = BCVersion;
  memcpy(INTEGER(code_vec) + 1, cb->code, cb->code_count * sizeof(int));

  SEXP const_pool;

  // Resize constant pool to actual size, copy over content
  const_pool = PROTECT(Rf_allocVector(VECSXP, cb->const_count));

  for (int i = 0; i < cb->const_count; i++)
    SET_VECTOR_ELT(const_pool, i, cb->const_items[i]);

  /* .Internal(mkCode(code, consts))
   * NOTE: Calling .Internal is not safe and subject to change, however we are not aware
   * of any other way to create a bytecode object. This is the only way that doesnt raise
   * automated CRAN check warnings
   */
  SEXP inner_call = PROTECT(Rf_lang3(MkCodeSymbol, code_vec, const_pool));
  SEXP full_call = PROTECT(Rf_lang2(InternalSymbol, inner_call));

  SEXP final_bcode = Rf_eval(full_call, R_BaseEnv);

  UNPROTECT(4); // code_vec, const_pool, inner_call, full_call
  return final_bcode;
}

static SEXP R_bcVersion() {
  SEXP call, res;

  // .Internal(bcVersion()) --- ?
  call = PROTECT(Rf_lang1(Rf_install("bcVersion")));
  call = PROTECT(Rf_lang2(Rf_install(".Internal"), call));

  res = PROTECT(Rf_eval(call, R_BaseEnv));

  UNPROTECT(3);
  return res;
}

SEXP compile(SEXP e, SEXP env, SEXP options, SEXP srcref) {

  // As compile() of GNU R: without srcref, the code buffer gets the srcref
  // of e.
  Loc loc = { srcref == R_NilValue, e, srcref };
  Arena arena = { NULL, 0 };
  CompilerEnv *cenv = make_cenv(&arena, env);
  CompilerContext *cntxt = make_toplevel_ctx(&arena, cenv, options);
#if RDEVEL_COMPILER
  // e is not a function body: return() has to use RETURNJMP (PR#19359)
  cntxt->need_return_jmp = true;
#endif

  add_cenv_vars(&arena, cenv, find_locals_list(R_NilValue, e, cntxt));

  if (may_call_browser(e, cntxt, "mayCallBrowser(e, cntxt)"))
    return e;
  else
    return gen_code(e, cntxt, loc);
}

// report is NULL or an R function. If it is a function, cmpfile calls
// report(i) before it compiles form i (1-based).
SEXP cmpfile(SEXP env, SEXP options, SEXP forms, SEXP nforms, SEXP cforms, SEXP srefs, SEXP report) {

  SEXP ret_cforms = PROTECT(Rf_allocVector(VECSXP, INTEGER(nforms)[0]));

  Arena arena = { NULL, 0 };
  CompilerEnv *cenv = make_cenv(&arena, env);
  CompilerContext *cntxt = make_toplevel_ctx(&arena, cenv, options);
  add_cenv_vars(&arena, cenv, find_locals_list(forms, R_NilValue, cntxt));

  for (int i = 0; i < INTEGER(nforms)[0]; i++) {

    SEXP e = VECTOR_ELT(forms, i);

    SEXP sref = R_NilValue;

    if (i < Rf_length(srefs)) {
      sref = VECTOR_ELT(srefs, i);
    }

    if (report != R_NilValue) {
      SEXP call = PROTECT(Rf_lang2(report, Rf_ScalarInteger(i + 1)));
      Rf_eval(call, R_BaseEnv);
      UNPROTECT(1);
    }

    Loc loc = { false, e, sref };

    if (!may_call_browser(e, cntxt, "mayCallBrowser(e, cntxt)"))
      SET_VECTOR_ELT(ret_cforms, i, gen_code(e, cntxt, loc));
    else
      SET_VECTOR_ELT(ret_cforms, i, VECTOR_ELT(cforms, i));
  }

  UNPROTECT(1);
  return ret_cforms;
}

// Registration of C functions
static const R_CallMethodDef CallEntries[] = {
  { "cmpfun", (DL_FUNC) &cmpfun, 2 },
  { "compile", (DL_FUNC) &compile, 4 },
  { "cmpfile", (DL_FUNC) &cmpfile, 7 },
  { NULL, NULL, 0 }
};

void R_init_crbcc(DllInfo *dll) {

  R_registerRoutines(dll, NULL, CallEntries, NULL, NULL);
  R_useDynamicSymbols(dll, FALSE);
  R_forceSymbols(dll, TRUE);

  R_TrueValue = Rf_ScalarLogical(1);
  R_FalseValue = Rf_ScalarLogical(0);

  ExpressionSymbol = Rf_install("expression");
  InternalSymbol = Rf_install(".Internal");
  IsBuiltinInternalSymbol = Rf_install("is.builtin.internal");
  LocalSymbol = Rf_install("local");
  MkCodeSymbol = Rf_install("mkCode");
  SrcrefSymbol = Rf_install("srcref");
  TmpSymbol = Rf_install("*tmp*");
  ValueSymbol = Rf_install("value");
  VtmpSymbol = Rf_install("*vtmp*");

  BCVersion = Rf_asInteger(R_bcVersion());
}

#pragma endregion

#pragma region Inlining mechanisms

bool cmp_builtin_default(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_builtin(e, cb, cntxt, false);
}

// Macro to reduce boilerplate for handler assignment
#define INLINE_HANDLER_CASE(NAMESTR, FN) \
  if (name[0] == NAMESTR[0] && strcmp(name, NAMESTR) == 0) { \
    *found = &FN; \
    return true; \
  }

// Finds the handler for a call to sym. info is the result of
// get_inline_info() for sym.
bool get_inline_handler(SEXP sym, InlineInfo info, HandlerFn *found) {

  const char *name = CHAR(PRINTNAME(sym));
  Inline in = info.in;

  if (in == BASE) {
    INLINE_HANDLER_CASE("{", inline_left_brace)
    INLINE_HANDLER_CASE("function", inline_function)
    INLINE_HANDLER_CASE("return", inline_return)
    INLINE_HANDLER_CASE("if", inline_if)
    INLINE_HANDLER_CASE("(", inline_left_parenthesis)
    INLINE_HANDLER_CASE("&&", inline_and)
    INLINE_HANDLER_CASE("||", inline_or)
    INLINE_HANDLER_CASE("repeat", inline_repeat)
    INLINE_HANDLER_CASE("next", inline_next)
    INLINE_HANDLER_CASE("break", inline_break)
    INLINE_HANDLER_CASE("while", inline_while)
    INLINE_HANDLER_CASE("for", inline_for)
    INLINE_HANDLER_CASE("+", inline_plus)
    INLINE_HANDLER_CASE("-", inline_minus)
    INLINE_HANDLER_CASE("*", inline_mul)
    INLINE_HANDLER_CASE("/", inline_div)
    INLINE_HANDLER_CASE("^", inline_pow)
    INLINE_HANDLER_CASE("exp", inline_exp)
    INLINE_HANDLER_CASE("sqrt", inline_sqrt)
    INLINE_HANDLER_CASE("log", inline_log)
    INLINE_HANDLER_CASE("==", inline_eq)
    INLINE_HANDLER_CASE("!=", inline_neq)
    INLINE_HANDLER_CASE("<", inline_lt)
    INLINE_HANDLER_CASE("<=", inline_le)
    INLINE_HANDLER_CASE(">", inline_gt)
    INLINE_HANDLER_CASE(">=", inline_ge)
    INLINE_HANDLER_CASE("&", inline_and2)
    INLINE_HANDLER_CASE("|", inline_or2)
    INLINE_HANDLER_CASE("!", inline_not)
    INLINE_HANDLER_CASE("=", cmp_assign)
    INLINE_HANDLER_CASE("<-", cmp_assign)
    INLINE_HANDLER_CASE("<<-", cmp_assign)
    INLINE_HANDLER_CASE("[", inline_subset)
    INLINE_HANDLER_CASE("[[", inline_subset2)
    INLINE_HANDLER_CASE("::", cmp_multi_colon)
    INLINE_HANDLER_CASE(":::", cmp_multi_colon)
    INLINE_HANDLER_CASE("with", inline_with)
    INLINE_HANDLER_CASE("require", inline_required)
    INLINE_HANDLER_CASE(":", inline_colon)
    INLINE_HANDLER_CASE("seq_along", inline_seq_along)
    INLINE_HANDLER_CASE("seq_len", inline_seq_len)
    INLINE_HANDLER_CASE(".Internal", cmp_dot_internal_call)
    INLINE_HANDLER_CASE("local", inline_local)
    INLINE_HANDLER_CASE("is.character", inline_is_character)
    INLINE_HANDLER_CASE("is.complex", inline_is_complex)
    INLINE_HANDLER_CASE("is.double", inline_is_double)
    INLINE_HANDLER_CASE("is.integer", inline_is_integer)
    INLINE_HANDLER_CASE("is.logical", inline_is_logical)
    INLINE_HANDLER_CASE("is.name", inline_is_name)
    INLINE_HANDLER_CASE("is.null", inline_is_null)
    INLINE_HANDLER_CASE("is.object", inline_is_object)
    INLINE_HANDLER_CASE("is.symbol", inline_is_symbol)
    INLINE_HANDLER_CASE("$", inline_dollar)
    INLINE_HANDLER_CASE(".Call", inline_c_call)
    INLINE_HANDLER_CASE("switch", inline_switch)

    if (is_in_c_set(name, math1funs)) {
      *found = &cmp_math_1;
      return true;
    }

    if (is_in_c_set(name, safe_base_internals)) {
      *found = &cmp_simple_internal;
      return true;
    }
  }

  if (in == STAT) {

    if (is_in_c_set(name, safe_stats_internals)) {
      *found = &cmp_simple_internal;
      return true;
    }
  }

  // get_inline_info() found sym in info.env. No R code ran after that, thus
  // do not search the environments again. As get() in findFunDef() of GNU R,
  // this forces a promise.
  SEXP def = R_getVarEx(sym, info.env, FALSE, R_UnboundValue);

  if (TYPEOF(def) == BUILTINSXP) {

    *found = &cmp_builtin_default;
    return true;

  } else if (TYPEOF(def) == SPECIALSXP) {

    *found = &cmp_special;
    return true;
  }

  return false;
}

bool get_setter_inline_handler(const char *name, Inline in, SetterHandlerFn *found) {

  if (in == BASE) {
    INLINE_HANDLER_CASE("$<-", dollar_setter_inline_handler)
    INLINE_HANDLER_CASE("@<-", at_setter_inline_handler)
    INLINE_HANDLER_CASE("[<-", inline_subassign_setter)
    INLINE_HANDLER_CASE("[[<-", inline_subassign2_setter)
  }

  return false;
}

bool get_getter_inline_handler(const char *name, Inline in, HandlerFn *found) {

  if (in == BASE) {
    INLINE_HANDLER_CASE("$", dollar_getter_inline_handler)
    INLINE_HANDLER_CASE("[", inline_subset_getter)
    INLINE_HANDLER_CASE("[[", inline_subset2_getter)
  }

  return false;
}

#undef INLINE_HANDLER_CASE
#pragma endregion

#pragma region Inline handlers

bool inline_left_brace(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  int n = Rf_length(e);
  if (n == 1) {

    cmp(R_NilValue, cb, cntxt, false, true);

  } else {

    Loc sloc = cb_savecurloc(cb);

    SEXP bsrefs = PROTECT(Rf_getAttrib(e, SrcrefSymbol));
    SEXP runner = CDR(e);

    if (n > 2) {

      CompilerContext *ncntxt = make_no_value_ctx(cntxt);

      for (int i = 2; i < n; i++) {

        SEXP subexp = CAR(runner);

        cb_setcurloc(cb, subexp, get_block_srcref(bsrefs, i));
        cmp(subexp, cb, ncntxt, false, false);
        PUTCODE(POP_OP);

        runner = CDR(runner);
      }
    }

    SEXP subexp = CAR(runner);
    cb_setcurloc(cb, subexp, get_block_srcref(bsrefs, n));
    cmp(subexp, cb, cntxt, false, false);
    cb_restorecurloc(cb, sloc);

    UNPROTECT(1); // bsrefs
  }


  return true;
}

bool inline_function(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  SEXP formals = CADR(e);
  SEXP body = CADDR(e);

  SEXP sref = R_NilValue;

  if (Rf_length(e) > 3)
    sref = CADDDR(e);

  CompilerEnv *fenv = make_fun_env(formals, body, cntxt);
  CompilerContext *ncntxt = make_function_ctx(cntxt, fenv, formals, body);

  if (may_call_browser(body, ncntxt, "mayCallBrowser(body, cntxt)")) {
    return false;
  }

  Loc loc = cb_savecurloc(cb);
  SEXP cbody = gen_code(body, ncntxt, loc);
  PROTECT(cbody);

  SEXP const_list = PROTECT(Rf_allocVector(VECSXP, 3));
  SET_VECTOR_ELT(const_list, 0, formals);
  SET_VECTOR_ELT(const_list, 1, cbody);
  SET_VECTOR_ELT(const_list, 2, sref);

  int ci = PUTCONST(const_list);
  PUTCODE(MAKECLOSURE_OP, ci);

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);

  UNPROTECT(2); // body, const_list
  return true;
}

bool inline_left_parenthesis(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (any_dots(e))
    return cmp_builtin(e, cb, cntxt, false);

  if (Rf_length(e) != 2) {

    notify_wrong_arg_count(CAR(e), cntxt, cb_savecurloc(cb));
    return cmp_builtin(e, cb, cntxt, false);
  }

  if (cntxt->tailcall) {

    CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
    cmp(CADR(e), cb, ncntxt, false, true);

    PUTCODE(VISIBLE_OP, RETURN_OP);
    return true;
  }

  cmp(CADR(e), cb, cntxt, false, true);
  return true;
}

bool inline_return(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (dots_or_missing(e) || Rf_length(e) > 2) {
    cmp_special(e, cb, cntxt);
    return true;
  }

  SEXP ret_expr;

  if (Rf_length(e) == 1) {
    ret_expr = R_NilValue;
  } else {
    ret_expr = CADR(e);
  }

  CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
  cmp(ret_expr, cb, ncntxt, false, true);

  if (cntxt->need_return_jmp)
    PUTCODE(RETURNJMP_OP);
  else
    PUTCODE(RETURN_OP);

  return true;
}

bool inline_if(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  // The handler of GNU R stops with the error of e[[2]] or e[[3]]. R makes
  // the same error here.
  if (Rf_length(e) < 3) {
    SEXP env = PROTECT(R_NewEnv(R_BaseEnv, FALSE, 0));
    Rf_defineVar(Rf_install("e"), e, env);
    SEXP index = PROTECT(Rf_ScalarReal(Rf_length(e) + 1));
    SEXP expr = PROTECT(Rf_lang3(R_Bracket2Symbol, Rf_install("e"), index));
    Rf_eval(expr, env);
    UNPROTECT(3); // env, index, expr
  }

  SEXP test = CADR(e);
  SEXP then = CADDR(e);
  SEXP eelse = R_NilValue;

  bool has_else = (Rf_length(e) == 4);

  if (has_else) {
    eelse = CADDDR(e);
  }

  Folded ct = constant_fold(test, cntxt, cb_savecurloc(cb));

  if (ct.folded) {

    PROTECT(ct.value);

    if (Rf_isLogical(ct.value) && Rf_length(ct.value) == 1) {

      int v = LOGICAL_ELT(ct.value, 0);

      if (v == TRUE) {

        cmp(then, cb, cntxt, false, true);

        UNPROTECT(1); // ct.value
        return true;

      } else if (v == FALSE) {

        if (has_else)
          cmp(eelse, cb, cntxt, false, true);
        else if (cntxt->tailcall)
          PUTCODE(LDNULL_OP, INVISIBLE_OP, RETURN_OP);
        else
          PUTCODE(LDNULL_OP);

        UNPROTECT(1); // ct.value
        return true;
      }
    }

    // if v is NA_LOGICAL, no folding
    UNPROTECT(1); // ct.value
  }

  CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
  cmp(test, cb, ncntxt, false, true);

  int callidx = PUTCONST(e);
  int else_label = cb_makelabel(cb);

  PUTCODE(BRIFNOT_OP, callidx, L(else_label));

  cmp(then, cb, cntxt, false, true);

  if (cntxt->tailcall) {

    cb_putlabel(cb, else_label);

    if (has_else)
      cmp(eelse, cb, cntxt, false, true);
    else {
      PUTCODE(LDNULL_OP, INVISIBLE_OP, RETURN_OP);
    }

  } else {

    int end_label = cb_makelabel(cb);
    PUTCODE(GOTO_OP, L(end_label));
    PUTLABEL(else_label);

    if (has_else)
      cmp(eelse, cb, cntxt, false, true);
    else
      PUTCODE(LDNULL_OP);

    cb_putlabel(cb, end_label);
  }

  return true;
}

bool inline_and(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  CompilerContext *ncntxt = make_arg_ctx(cntxt);
  int callidx = PUTCONST(e);
  int label = cb_makelabel(cb);

  cmp(CADR(e), cb, ncntxt, false, true);

  PUTCODE(AND1ST_OP, callidx, L(label));

  cmp(CADDR(e), cb, ncntxt, false, true);

  PUTCODE(AND2ND_OP, callidx);
  PUTLABEL(label);

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);

  return true;
}

bool inline_or(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  CompilerContext *ncntxt = make_arg_ctx(cntxt);
  int callidx = PUTCONST(e);
  int label = cb_makelabel(cb);

  cmp(CADR(e), cb, ncntxt, false, true);

  PUTCODE(OR1ST_OP, callidx, L(label));

  cmp(CADDR(e), cb, ncntxt, false, true);

  PUTCODE(OR2ND_OP, callidx);
  PUTLABEL(label);

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);

  return true;
}

// forward declaration - circular dep.
bool check_skip_loop_cntxt(SEXP e, CompilerContext *cntxt, bool breakOK);

bool is_loop_stop_fun(const char *fname, CompilerContext *cntxt) {

  const char *stop_set[] = { "function", "for", "while", "repeat", NULL };
  return is_in_c_set(fname, stop_set) && is_base_var(Rf_install(fname), cntxt);
}

bool is_loop_top_fun(const char *fname, CompilerContext *cntxt) {

  const char *top_set[] = { "(", "{", "if", NULL };
  return is_in_c_set(fname, top_set) && is_base_var(Rf_install(fname), cntxt);
}

bool check_skip_loop_cntxt_list(SEXP elist, CompilerContext *cntxt, bool breakOK) {
  SEQ_ALONG(s, elist) {
    SEXP a = CAR(s);
    if (a != R_MissingArg) {
      if (!check_skip_loop_cntxt(a, cntxt, breakOK)) {
        return false;
      }
    }
  }
  return true;
}

bool check_skip_loop_cntxt(SEXP e, CompilerContext *cntxt, bool breakOK) {

  if (TYPEOF(e) == LANGSXP) {

    SEXP fun = CAR(e);

    if (TYPEOF(fun) == SYMSXP) {

      const char *fname = CHAR(PRINTNAME(fun));

      if (!breakOK && (strcmp(fname, "break") == 0 || strcmp(fname, "next") == 0)) {
        return false;
      }

      if (is_loop_stop_fun(fname, cntxt)) {
        return true;
      }

      if (is_loop_top_fun(fname, cntxt)) {
        return check_skip_loop_cntxt_list(CDR(e), cntxt, breakOK);
      }

      if (strcmp(fname, "eval") == 0 ||
          strcmp(fname, "evalq") == 0 ||
          strcmp(fname, "source") == 0) {
        return false;
      }

      return check_skip_loop_cntxt_list(CDR(e), cntxt, false);
    } else {
      return check_skip_loop_cntxt_list(e, cntxt, false);
    }
  }

  return true;
}

void cmp_repeat_body(SEXP body, CodeBuffer *cb, CompilerContext *cntxt) {

  int loop_label = cb_makelabel(cb);
  int end_label = cb_makelabel(cb);

  PUTLABEL(loop_label);

  CompilerContext *lcntxt = make_loop_ctx(cntxt, loop_label, end_label);

  cmp(body, cb, lcntxt, false, true);
  PUTCODE(POP_OP, GOTO_OP, L(loop_label));
  PUTLABEL(end_label);
}

bool inline_repeat(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  SEXP body = CADR(e);

  if (check_skip_loop_cntxt(body, cntxt, true)) {

    cmp_repeat_body(body, cb, cntxt);

  } else {

    cntxt->need_return_jmp = true;

    int ljmpend_label = cb_makelabel(cb);

    PUTCODE(STARTLOOPCNTXT_OP, 0, L(ljmpend_label));

    cmp_repeat_body(body, cb, cntxt);

    PUTLABEL(ljmpend_label);
    PUTCODE(ENDLOOPCNTXT_OP, 0);
  }

  PUTCODE(LDNULL_OP);

  if (cntxt->tailcall)
    PUTCODE(INVISIBLE_OP, RETURN_OP);

  return true;
}

bool inline_break(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (cntxt->loop.null) {

    notify_wrong_break_next(CAR(e), cntxt, cb_savecurloc(cb));
    return cmp_special(e, cb, cntxt);

  } else if (cntxt->loop.goto_ok) {

    PUTCODE(GOTO_OP, L(cntxt->loop.end_label_id));
    return true;
  }

  return cmp_special(e, cb, cntxt);
}

bool inline_next(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (cntxt->loop.null) {
    notify_wrong_break_next(CAR(e), cntxt, cb_savecurloc(cb));
    cmp_special(e, cb, cntxt);
    return true;
  }

  if (cntxt->loop.goto_ok) {
    PUTCODE(GOTO_OP, L(cntxt->loop.loop_label_id));
    return true;
  }

  cmp_special(e, cb, cntxt);
  return true;
}

bool cmp_while_body(SEXP call, SEXP condition, SEXP body, CodeBuffer *cb, CompilerContext *cntxt) {

  int loop_label = cb_makelabel(cb);
  int end_label = cb_makelabel(cb);

  cb_putlabel(cb, loop_label);

  CompilerContext *lcntxt = make_loop_ctx(cntxt, loop_label, end_label);

  cmp(condition, cb, lcntxt, false, true);

  int callidx = PUTCONST(call);

  PUTCODE(BRIFNOT_OP, callidx, L(end_label));

  cmp(body, cb, lcntxt, false, true);

  PUTCODE(POP_OP, GOTO_OP, L(loop_label));
  PUTLABEL(end_label);

  return true;
}

bool inline_while(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  SEXP condition = CADR(e);
  SEXP body = CADDR(e);

  if (check_skip_loop_cntxt(condition, cntxt, true) && check_skip_loop_cntxt(body, cntxt, true)) {

    cmp_while_body(e, condition, body, cb, cntxt);

  } else {

    cntxt->need_return_jmp = true;
    int ljmpend = cb_makelabel(cb);

    PUTCODE(STARTLOOPCNTXT_OP, 0, L(ljmpend));

    cmp_while_body(e, condition, body, cb, cntxt);

    cb_putlabel(cb, ljmpend);

    PUTCODE(ENDLOOPCNTXT_OP, 0);
  }

  PUTCODE(LDNULL_OP);

  if (cntxt->tailcall)
    PUTCODE(INVISIBLE_OP, RETURN_OP);

  return true;
}

bool cmp_for_body(int callidx, SEXP body, int ci, CodeBuffer *cb, CompilerContext *cntxt) {

  int body_label = cb_makelabel(cb);
  int loop_label = cb_makelabel(cb);
  int end_label = cb_makelabel(cb);

  if (ci < 0) {

    PUTCODE(GOTO_OP, L(loop_label));

  } else {

    PUTCODE(STARTFOR_OP, callidx, ci, L(loop_label));
  }

  PUTLABEL(body_label);

  CompilerContext *lcntxt = make_loop_ctx(cntxt, loop_label, end_label);
  cmp(body, cb, lcntxt, false, true);

  PUTCODE(POP_OP);
  cb_putlabel(cb, loop_label);
  PUTCODE(STEPFOR_OP, L(body_label));
  cb_putlabel(cb, end_label);

  return true;
}

bool inline_for(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  SEXP sym = CADR(e);
  SEXP seq = CADDR(e);
  SEXP body = CADDDR(e);

  if (!Rf_isSymbol(sym))
    return false;

  CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
  cmp(seq, cb, ncntxt, false, true);

  int ci = PUTCONST(sym);
  int callidx = PUTCONST(e);

  if (check_skip_loop_cntxt(body, cntxt, true)) {

    cmp_for_body(callidx, body, ci, cb, cntxt);

  } else {

    cntxt->need_return_jmp = true;
    int ctxt_label = cb_makelabel(cb);

    PUTCODE(STARTFOR_OP, callidx, ci, L(ctxt_label));
    cb_putlabel(cb, ctxt_label);

    int ljmpend_label = cb_makelabel(cb);
    PUTCODE(STARTLOOPCNTXT_OP, 1, L(ljmpend_label));

    cmp_for_body(-1, body, -1, cb, cntxt);

    PUTLABEL(ljmpend_label);
    PUTCODE(ENDLOOPCNTXT_OP, 1);
  }

  PUTCODE(ENDFOR_OP);

  if (cntxt->tailcall)
    PUTCODE(INVISIBLE_OP, RETURN_OP);

  return true;
}

bool cmp_prim_1(SEXP e, CodeBuffer *cb, int op, CompilerContext *cntxt) {

  if (dots_or_missing(CDR(e))) {
    cmp_builtin(e, cb, cntxt, false);
    return true;
  }

  if (Rf_length(e) != 2) {
    notify_wrong_arg_count(CAR(e), cntxt, cb_savecurloc(cb));
    cmp_builtin(e, cb, cntxt, false);
    return true;
  }

  CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
  cmp(CADR(e), cb, ncntxt, false, true);
  int ci = PUTCONST(e);
  PUTCODE(op, ci);

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);

  return true;
}

bool cmp_prim_2(SEXP e, CodeBuffer *cb, int op, CompilerContext *cntxt) {

  if (dots_or_missing(CDR(e))) {
    return cmp_builtin(e, cb, cntxt, false);
  }

  if (Rf_length(e) != 3) {
    notify_wrong_arg_count(CAR(e), cntxt, cb_savecurloc(cb));
    return cmp_builtin(e, cb, cntxt, false);
  }

  CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
  cmp(CADR(e), cb, ncntxt, false, true);

  ncntxt = make_arg_ctx(cntxt);
  cmp(CADDR(e), cb, ncntxt, false, true);
  int ci = PUTCONST(e);
  PUTCODE(op, ci);

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);

  return true;
}

bool inline_plus(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  if (Rf_length(e) == 3)
    return cmp_prim_2(e, cb, ADD_OP, cntxt);
  else
    return cmp_prim_1(e, cb, UPLUS_OP, cntxt);
}

bool inline_minus(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  if (Rf_length(e) == 3)
    return cmp_prim_2(e, cb, SUB_OP, cntxt);
  else
    return cmp_prim_1(e, cb, UMINUS_OP, cntxt);
}

bool inline_mul(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, MUL_OP, cntxt);
}

bool inline_div(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, DIV_OP, cntxt);
}

bool inline_pow(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, EXPT_OP, cntxt);
}

bool inline_exp(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_1(e, cb, EXP_OP, cntxt);
}

bool inline_sqrt(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_1(e, cb, SQRT_OP, cntxt);
}

bool inline_log(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  SEXP names = PROTECT(Rf_getAttrib(e, R_NamesSymbol));

  if (dots_or_missing(e) || names != R_NilValue || Rf_length(e) < 2 || Rf_length(e) > 3) {

    UNPROTECT(1); // names
    return cmp_special(e, cb, cntxt);

  } else {

    int ci = PUTCONST(e);
    CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
    cmp(CADR(e), cb, ncntxt, false, true);

    if (Rf_length(e) == 2) {
      PUTCODE(LOG_OP, ci);
    } else {
      ncntxt = make_arg_ctx(cntxt);
      cmp(CADDR(e), cb, ncntxt, false, true);
      PUTCODE(LOGBASE_OP, ci);
    }
  }

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);

  UNPROTECT(1); // names
  return true;
}

bool cmp_math_1(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (dots_or_missing(CDR(e))) {
    return cmp_builtin(e, cb, cntxt, false);
  }
  if (Rf_length(e) != 2) {
    notify_wrong_arg_count(CAR(e), cntxt, cb_savecurloc(cb));
    return cmp_builtin(e, cb, cntxt, false);
  }

  const char *name = CHAR(PRINTNAME(CAR(e)));

  int idx = -1;

  for (size_t i = 0; math1funs[i] != NULL; i++) {
    if (strcmp(name, math1funs[i]) == 0) {
      idx = i;
      break;
    }
  }

  if (idx == -1) {
    cntxt_stop("cannot compile this expression", cntxt, cb_savecurloc(cb));
  }

  CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
  cmp(CADR(e), cb, ncntxt, false, true);
  int ci = PUTCONST(e);
  PUTCODE(MATH1_OP, ci, idx);

  if (cntxt->tailcall)
    PUTCODE(RETURN_OP);

  return true;
}

bool inline_eq(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, EQ_OP, cntxt);
}

bool inline_neq(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, NE_OP, cntxt);
}

bool inline_lt(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, LT_OP, cntxt);
}

bool inline_le(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, LE_OP, cntxt);
}

bool inline_ge(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, GE_OP, cntxt);
}

bool inline_gt(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, GT_OP, cntxt);
}

bool inline_and2(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, AND_OP, cntxt);
}

bool inline_or2(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, OR_OP, cntxt);
}

bool inline_not(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_1(e, cb, NOT_OP, cntxt);
}

//
// Assignment inlining
//

typedef struct FlattenedPlace {

  SEXP origplaces;
  SEXP places;

} FlattenedPlace;

SEXP get_assign_fun(Arena *arena, SEXP fun) {
  if (TYPEOF(fun) == SYMSXP) {
    const char *base = CHAR(PRINTNAME(fun));
    size_t n = strlen(base);

    char *name = (char *) arena_alloc(arena, n + 3, sizeof(char));
    memcpy(name, base, n);
    name[n] = '<';
    name[n + 1] = '-';
    name[n + 2] = '\0';

    return Rf_install(name);
  }

  if (TYPEOF(fun) == LANGSXP && Rf_length(fun) == 3) {
    SEXP op = CAR(fun);

    if (op == R_DoubleColonSymbol || op == R_TripleColonSymbol) {
      SEXP member = CADDR(fun);

      if (TYPEOF(member) == SYMSXP) {
        const char *base = CHAR(PRINTNAME(member));
        size_t n = strlen(base);

        char *name = (char *) arena_alloc(arena, n + 3, sizeof(char));
        memcpy(name, base, n);
        name[n] = '<';
        name[n + 1] = '-';
        name[n + 2] = '\0';

        return Rf_lang3(op, CADR(fun), Rf_install(name));
      }
    }
  }

  return R_NilValue;
}

bool try_getter_inline(SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  SEXP fun_sym = CAR(call);
  if (TYPEOF(fun_sym) != SYMSXP)
    return false;

  const char *name = CHAR(PRINTNAME(fun_sym));
  InlineInfo info = get_inline_info(fun_sym, cntxt, false);

  if (!info.can_inline) {
    return false;
  } else {

    HandlerFn h;
    bool found = get_getter_inline_handler(name, info.in, &h);

    if (found) {
      return h(call, cb, cntxt);
    } else {
      return false;
    }
  }
}

bool try_setter_inline(SEXP afun, SEXP place, SEXP origplace, SEXP call,
                       CodeBuffer *cb, CompilerContext *cntxt) {

  if (TYPEOF(afun) != SYMSXP)
    return false;

  const char *name = CHAR(PRINTNAME(afun));
  InlineInfo info = get_inline_info(afun, cntxt, false);

  if (!info.can_inline) {
    return false;
  } else {

    SetterHandlerFn h;
    bool found = get_setter_inline_handler(name, info.in, &h);

    if (found) {
      return h(afun, place, origplace, call, cb, cntxt);
    } else {
      return false;
    }
  }
}

void cmp_getter_call(SEXP place, SEXP origplace, CodeBuffer *cb, CompilerContext *cntxt) {

  CompilerContext *ncntxt = make_call_ctx(cntxt, place);
  Loc sloc = cb_savecurloc(cb);
  cb_setcurexpr(cb, origplace);
  SEXP fun = CAR(place);

  if (TYPEOF(fun) == SYMSXP) {
    if (!try_getter_inline(place, cb, ncntxt)) {

      int ci = PUTCONST(fun);
      PUTCODE(GETFUN_OP, ci, PUSHNULLARG_OP);

      cmp_call_args(CDDR(place), cb, ncntxt, false);

      int cci = PUTCONST(place);
      PUTCODE(GETTER_CALL_OP, cci, SWAP_OP);
    }
  } else {

    cmp(fun, cb, ncntxt, false, true);
    PUTCODE(CHECKFUN_OP, PUSHNULLARG_OP);
    cmp_call_args(CDDR(place), cb, ncntxt, false);

    int cci = PUTCONST(place);
    PUTCODE(GETTER_CALL_OP, cci, SWAP_OP);
  }

  cb_restorecurloc(cb, sloc);
}

SEXP copy_spine_and_append_value(SEXP args, SEXP vexpr) {

  SEXP dummy = PROTECT(Rf_allocList(1));
  SEXP tail = dummy;

  for (SEXP s = args; s != R_NilValue; s = CDR(s)) {

    SEXP node = PROTECT(Rf_allocList(1));
    SETCAR(node, CAR(s));
    SET_TAG(node, TAG(s));

    SETCDR(tail, node);
    tail = node;

    UNPROTECT(1); // node
  }

  SEXP val_node = PROTECT(Rf_allocList(1));
  SETCAR(val_node, vexpr);
  SET_TAG(val_node, ValueSymbol);

  SETCDR(tail, val_node);
  UNPROTECT(1); // val_node

  SEXP result = CDR(dummy);
  UNPROTECT(1); // dummy

  return result;
}

/*
 * NOTE: this is messy (works tho)
 * Look into simplifying
*/
void cmp_setter_call(SEXP place, SEXP origplace, SEXP vexpr, CodeBuffer *cb, CompilerContext *cntxt) {

  SEXP afun = get_assign_fun(cntxt->arena, CAR(place));
  PROTECT(afun);

  SEXP tmp_name = TmpSymbol;

  SEXP acall_args = PROTECT(copy_spine_and_append_value(CDDR(place), vexpr));

  SEXP another_inner = PROTECT(LCONS(tmp_name, acall_args));
  // Keep the tag of the first argument, as GNU R does, for example x in
  // `f<-`(x = *tmp*, value = value).
  SET_TAG(another_inner, TAG(CDR(place)));
  SEXP acall = PROTECT(LCONS(afun, another_inner));

  CompilerContext *ncntxt = make_call_ctx(cntxt, acall);
  Loc sloc = cb_savecurloc(cb);

  SEXP cexpr_args = PROTECT(copy_spine_and_append_value(CDDR(origplace), vexpr));

  SEXP third_inner = PROTECT(LCONS(CADR(origplace), cexpr_args));
  SET_TAG(third_inner, TAG(CDR(origplace)));
  SEXP cexpr = PROTECT(LCONS(afun, third_inner));

  cb_setcurexpr(cb, cexpr);

  if (afun == R_NilValue) {
    cntxt_stop("invalid function in complex assignment", cntxt, cb_savecurloc(cb));
  } else if (TYPEOF(afun) == SYMSXP) {
    if (!try_setter_inline(afun, place, origplace, acall, cb, ncntxt)) {

      int ci = PUTCONST(afun);
      PUTCODE(GETFUN_OP, ci, PUSHNULLARG_OP);

      cmp_call_args(CDDR(place), cb, ncntxt, false);

      int cci = PUTCONST(acall);
      int cvi = PUTCONST(vexpr);
      PUTCODE(SETTER_CALL_OP, cci, cvi);
    }
  } else {
    cmp(afun, cb, ncntxt, false, true);
    PUTCODE(CHECKFUN_OP, PUSHNULLARG_OP);
    cmp_call_args(CDDR(place), cb, ncntxt, false);

    int cci = PUTCONST(acall);
    int cvi = PUTCONST(vexpr);
    PUTCODE(SETTER_CALL_OP, cci, cvi);
  }

  cb_restorecurloc(cb, sloc);
  UNPROTECT(7); // afun, acall_args, acall, cexpr_args, cexpr, another_inner, third_inner
}

FlattenedPlace flatten_place(SEXP place, CompilerContext *cntxt, Loc loc) {

  int count = 0;
  SEXP p = place;

  while (TYPEOF(p) == LANGSXP) {
    if (Rf_length(p) < 2) {
      cntxt_stop("bad assignment 1", cntxt, loc);
    }
    count++;
    p = CADR(p);
  }

  if (TYPEOF(p) != SYMSXP) {
    cntxt_stop("bad assignment 2", cntxt, loc);
  }

  SEXP places = PROTECT(Rf_allocVector(VECSXP, count));
  SEXP origplaces = PROTECT(Rf_allocVector(VECSXP, count));

  SEXP tmp_name = TmpSymbol;

  p = place;

  for (int i = 0; i < count; i++) {
    SET_VECTOR_ELT(origplaces, i, p);

    SEXP new_args = PROTECT(Rf_allocList(1));
    SETCAR(new_args, tmp_name);
    SET_TAG(new_args, TAG(CDR(p)));
    SETCDR(new_args, CDDR(p));

    SEXP tplace = PROTECT(Rf_allocLang(1));
    SETCAR(tplace, CAR(p));
    SET_TAG(tplace, TAG(p));
    SETCDR(tplace, new_args);

    SET_VECTOR_ELT(places, i, tplace);
    UNPROTECT(2); // tplace, new_args

    p = CADR(p);
  }

  FlattenedPlace result;
  result.places = places;
  result.origplaces = origplaces;

  UNPROTECT(2); // places, origplaces
  return result;
}

/*
 *  It seems somehow appropriate at this point to mention that the section in the GNU-R compiler noweb implementing
 *  the compiler semantics starts with the following comment:
 *  
 *    "
 *    It seems somehow appropriate at this point to mention that the code in eval.c implementing the
 *    interpreter semantics starts with the following comment:
 *  
 *       *
 *       * Assignments for complex LVAL specifications. This is the stuff that
 *       * nightmares are made of ...
 *     "
 */
bool cmp_complex_assign(SEXP symbol, SEXP lhs, SEXP value, bool superAssign, CodeBuffer *cb, CompilerContext *cntxt) {

  int start_op, end_op;

  if (superAssign) {
    start_op = STARTASSIGN2_OP;
    end_op = ENDASSIGN2_OP;
  } else {
    if (!find_var(symbol, cntxt)) {
      notify_undef_var(symbol, cntxt, cb_savecurloc(cb));
    }
    start_op = STARTASSIGN_OP;
    end_op = ENDASSIGN_OP;
  }

  if (!cntxt->toplevel)
    PUTCODE(INCLNKSTK_OP);

  // Compile the value to be assigned
#if RDEVEL_COMPILER
  // Below the top level, INCLNKSTK has put a value on the stack, so break
  // or next in the value cannot be a GOTO (PR#19252)
  CompilerContext *ncntxt = cntxt->toplevel ? make_non_tail_call_ctx(cntxt) : make_arg_ctx(cntxt);
#else
  CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
#endif
  cmp(value, cb, ncntxt, false, true);

  // Prepare constant for the symbol and emit start of assignment
  int csi = PUTCONST(symbol);
  PUTCODE(start_op, csi);

  // Prepare context for arguments/indices
  ncntxt = make_arg_ctx(cntxt);
  FlattenedPlace flat = flatten_place(lhs, cntxt, cb_savecurloc(cb));
  PROTECT(flat.origplaces);
  PROTECT(flat.places);

  int n_places = Rf_length(flat.places);

  for (int i = n_places - 1; i >= 1; i--) {
    cmp_getter_call(VECTOR_ELT(flat.places, i),
                    VECTOR_ELT(flat.origplaces, i),
                    cb, ncntxt);
  }

  // Emit the primary setter (the actual replacement)
  cmp_setter_call(VECTOR_ELT(flat.places, 0),
                  VECTOR_ELT(flat.origplaces, 0),
                  value, cb, ncntxt);

  // Emit the remaining setters in forward order to rebuild the object
  SEXP vtmp_name = VtmpSymbol;
  for (int i = 1; i < n_places; i++) {
    cmp_setter_call(VECTOR_ELT(flat.places, i),
                    VECTOR_ELT(flat.origplaces, i),
                    vtmp_name, cb, ncntxt);
  }

  PUTCODE(end_op, csi);

  if (!cntxt->toplevel)
    PUTCODE(DECLNKSTK_OP);

  if (cntxt->tailcall)
    PUTCODE(INVISIBLE_OP, RETURN_OP);

  UNPROTECT(2); // flat.origplaces, flat.places
  return true;
}

bool check_assign(SEXP e, CompilerContext *cntxt, Loc loc) {

  if (Rf_length(e) != 3)
    return false;

  SEXP place = CADR(e);

  if (TYPEOF(place) == SYMSXP || (TYPEOF(place) == STRSXP && Rf_length(place) == 1)) {
    return true;
  }

  while (TYPEOF(place) == LANGSXP) {
    SEXP fun = CAR(place);

    bool is_valid_fun = (TYPEOF(fun) == SYMSXP);

    if (!is_valid_fun && TYPEOF(fun) == LANGSXP && Rf_length(fun) == 3) {
      SEXP fun_head = CAR(fun);
      if (TYPEOF(fun_head) == SYMSXP) {
        if (fun_head == R_DoubleColonSymbol || fun_head == R_TripleColonSymbol) {
          is_valid_fun = true;
        }
      }
    }

    if (!is_valid_fun) {
      notify_bad_assign_fun(cntxt, loc);
      return false;
    }

    place = CADR(place);
  }

  return (TYPEOF(place) == SYMSXP);
}

bool cmp_symbol_assign(SEXP symbol, SEXP value, bool super_assign, CodeBuffer *cb, CompilerContext *cntxt) {

  CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
  cmp(value, cb, ncntxt, false, true);

  int ci = PUTCONST(symbol);
  if (super_assign)
    PUTCODE(SETVAR2_OP);
  else
    PUTCODE(SETVAR_OP);

  PUTCODE(ci);

  if (cntxt->tailcall)
    PUTCODE(INVISIBLE_OP, RETURN_OP);

  return true;
}

bool cmp_assign(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (!check_assign(e, cntxt, cb_savecurloc(cb))) {
    return cmp_special(e, cb, cntxt);
  }

  bool super_assign = (strcmp(CHAR(PRINTNAME(CAR(e))), "<<-") == 0);

  SEXP lhs = CADR(e);
  SEXP value = CADDR(e);

  SEXP symbol = get_assigned_var(e, cntxt);

  if (super_assign && !find_var(symbol, cntxt)) {
    notify_no_super_assign_var(symbol, cntxt, cb_savecurloc(cb));
  }

  if (Rf_isSymbol(lhs) || TYPEOF(lhs) == STRSXP) {
    return cmp_symbol_assign(symbol, value, super_assign, cb, cntxt);
  } else if (TYPEOF(lhs) == LANGSXP) {
    return cmp_complex_assign(symbol, lhs, value, super_assign, cb, cntxt);
  } else {
    return cmp_special(e, cb, cntxt);
  }

  return true;
}

bool dollar_setter_inline_handler(SEXP afun, SEXP place, SEXP orig, SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  if (any_dots(place) || Rf_length(place) != 3) {
    return false;
  }

  SEXP sym = CADDR(place);

  if (TYPEOF(sym) == STRSXP && Rf_length(sym) > 0) {
    sym = Rf_installTrChar(STRING_ELT(sym, 0));
  }

  if (Rf_isSymbol(sym)) {

    int ci = PUTCONST(call);
    int csi = PUTCONST(sym);

    PUTCODE(DOLLARGETS_OP, ci, csi);
    return true;
  }

  return false;
}

bool dollar_getter_inline_handler(SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  if (any_dots(call) || Rf_length(call) != 3) {
    return false;
  }

  SEXP sym = CADDR(call);

  if (TYPEOF(sym) == STRSXP && Rf_length(sym) > 0) {
    sym = Rf_installTrChar(STRING_ELT(sym, 0));
  }

  if (Rf_isSymbol(sym)) {

    int ci = PUTCONST(call);
    int csi = PUTCONST(sym);

    PUTCODE(DUP2ND_OP, DOLLAR_OP, ci, csi, SWAP_OP);
    return true;
  }

  return false;
}

bool at_setter_inline_handler(SEXP afun, SEXP place, SEXP orig, SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  if (!dots_or_missing(place) && Rf_length(place) == 3 && TYPEOF(CADDR(place)) == SYMSXP) {

    SEXP place_cp = PROTECT(Rf_duplicate(place));

    SETCADDR(place_cp, Rf_ScalarString(PRINTNAME(CADDR(place_cp))));

    SEXP i = call;
    for (; CDR(i) != R_NilValue; i = CDR(i))
      ;

    cmp_setter_call(place_cp, orig, CAR(i), cb, cntxt);

    UNPROTECT(1); // place_cp
    return true;
  }

  return false;
}

typedef struct dfltop {
  int code;
  bool rank;
} dfltop;

bool has_names(SEXP place) {
  for (SEXP s = place; s != R_NilValue; s = CDR(s)) {
    if (TAG(s) != R_NilValue) {
      return true;
    }
  }

  return false;
}

void cmp_indices(SEXP indices, CodeBuffer *cb, CompilerContext *cntxt) {

  for (SEXP i = indices; i != R_NilValue; i = CDR(i)) {
    cmp(CAR(i), cb, cntxt, true, true);
  }
}

bool cmp_subset_dispatch(int start_op, dfltop dfltop, SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (dots_or_missing(e) || has_names(e) || Rf_length(e) < 3) {
    return false;
  } else {

    SEXP oe = CADR(e);
    if (oe == R_MissingArg) {
      return false;
    }

    CompilerContext *ncntxt = make_arg_ctx(cntxt);
    int ci = PUTCONST(e);
    int label = cb_makelabel(cb);

    cmp(oe, cb, ncntxt, false, true);

    PUTCODE(start_op, ci, L(label));

    SEXP indices = CDDR(e);
    cmp_indices(indices, cb, ncntxt);

    if (dfltop.rank)
      PUTCODE(dfltop.code, ci, Rf_length(indices));
    else
      PUTCODE(dfltop.code, ci);

    PUTLABEL(label);

    if (cntxt->tailcall)
      PUTCODE(RETURN_OP);

    return true;
  }

  return false;
}

bool cmp_dispatch(int start_op, int dflt_op, SEXP e, CodeBuffer *cb, CompilerContext *cntxt, bool missing_ok) {

  if ((missing_ok && any_dots(e)) ||
      (!missing_ok && dots_or_missing(e)) ||
      Rf_length(e) == 1) {
    cmp_special(e, cb, cntxt);
  } else {

    int ne = Rf_length(e);
    SEXP oe = CADR(e);

    if (oe == R_MissingArg)
      cmp_special(e, cb, cntxt);
    else {

      CompilerContext *ncntxt = make_arg_ctx(cntxt);
      cmp(oe, cb, ncntxt, false, true);
      int ci = PUTCONST(e);
      int end_label = cb_makelabel(cb);

      PUTCODE(start_op, ci, L(end_label));

      if (ne > 2)
        cmp_builtin_args(CDDR(e), cb, cntxt, missing_ok);

      PUTCODE(dflt_op);
      PUTLABEL(end_label);

      if (cntxt->tailcall)
        PUTCODE(RETURN_OP);
    }
  }

  return true;
}

bool cmp_setter_dispatch(int start_op, int dflt_op, SEXP afun, SEXP place, SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  if (any_dots(place))
    return false;
  else {

    int ci = PUTCONST(call);
    int end_label = cb_makelabel(cb);

    PUTCODE(start_op, ci, L(end_label));

    if (Rf_length(place) > 2) {
      cmp_builtin_args(CDDR(place), cb, cntxt, true);
    }

    PUTCODE(dflt_op);
    PUTLABEL(end_label);
    return true;
  }
}

bool inline_subset(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (dots_or_missing(e) || has_names(e) || Rf_length(e) < 3) {
    return cmp_dispatch(STARTSUBSET_OP, DFLTSUBSET_OP, e, cb, cntxt, true);
  } else {

    int nidx = Rf_length(e) - 2;
    dfltop dfltop;

    if (nidx == 1) {
      dfltop.code = VECSUBSET_OP;
      dfltop.rank = false;
    } else if (nidx == 2) {
      dfltop.code = MATSUBSET_OP;
      dfltop.rank = false;
    } else {
      dfltop.code = SUBSET_N_OP;
      dfltop.rank = true;
    }

    return cmp_subset_dispatch(STARTSUBSET_N_OP, dfltop, e, cb, cntxt);
  }
}

bool inline_subset2(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (dots_or_missing(e) || has_names(e) || Rf_length(e) < 3) {
    return cmp_dispatch(STARTSUBSET2_OP, DFLTSUBSET2_OP, e, cb, cntxt, true);
  } else {

    int nidx = Rf_length(e) - 2;
    dfltop dfltop;

    if (nidx == 1) {
      dfltop.code = VECSUBSET2_OP;
      dfltop.rank = false;
    } else if (nidx == 2) {
      dfltop.code = MATSUBSET2_OP;
      dfltop.rank = false;
    } else {
      dfltop.code = SUBSET2_N_OP;
      dfltop.rank = true;
    }

    return cmp_subset_dispatch(STARTSUBSET2_N_OP, dfltop, e, cb, cntxt);
  }
}

bool cmp_subassign_dispatch(int start_op, dfltop dfltop, SEXP afun, SEXP place, SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  if (dots_or_missing(place) || has_names(place) || Rf_length(place) < 3) {
    cntxt_stop("cannot compile this expression", cntxt, cb_savecurloc(cb));
    return false;
  } else {
    int ci = PUTCONST(call);
    int label = cb_makelabel(cb);

    PUTCODE(start_op, ci, L(label));

    SEXP indices = CDDR(place);
    cmp_indices(indices, cb, cntxt);

    PUTCODE(dfltop.code, ci);

    if (dfltop.rank)
      PUTCODE(Rf_length(indices));

    PUTLABEL(label);
    return true;
  }
}

bool inline_subassign_setter(SEXP afun, SEXP place, SEXP orig, SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  bool any_names = has_names(place);

  if (dots_or_missing(place) || any_names || Rf_length(place) < 3) {
    return cmp_setter_dispatch(STARTSUBASSIGN_OP, DFLTSUBASSIGN_OP, afun, place, call, cb, cntxt);
  } else {

    int nidx = Rf_length(place) - 2;
    dfltop dfltop;

    if (nidx == 1) {
      dfltop.code = VECSUBASSIGN_OP;
      dfltop.rank = false;
    } else if (nidx == 2) {
      dfltop.code = MATSUBASSIGN_OP;
      dfltop.rank = false;
    } else {
      dfltop.code = SUBASSIGN_N_OP;
      dfltop.rank = true;
    }

    return cmp_subassign_dispatch(STARTSUBASSIGN_N_OP, dfltop, afun, place, call, cb, cntxt);
  }
}

bool inline_subassign2_setter(SEXP afun, SEXP place, SEXP orig, SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  bool any_names = has_names(place);

  if (dots_or_missing(place) || any_names || Rf_length(place) < 3) {
    return cmp_setter_dispatch(STARTSUBASSIGN2_OP, DFLTSUBASSIGN2_OP, afun, place, call, cb, cntxt);
  } else {

    int nidx = Rf_length(place) - 2;
    dfltop dfltop;

    if (nidx == 1) {
      dfltop.code = VECSUBASSIGN2_OP;
      dfltop.rank = false;
    } else if (nidx == 2) {
      dfltop.code = MATSUBASSIGN2_OP;
      dfltop.rank = false;
    } else {
      dfltop.code = SUBASSIGN2_N_OP;
      dfltop.rank = true;
    }

    return cmp_subassign_dispatch(STARTSUBASSIGN2_N_OP, dfltop, afun, place, call, cb, cntxt);
  }
}

bool cmp_getter_dispatch(int start_op, int dflt_op, SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  if (any_dots(call)) {
    return false; // punt
  } else {

    int ci = PUTCONST(call);
    int end_label = cb_makelabel(cb);

    PUTCODE(DUP2ND_OP, start_op, ci, L(end_label));

    if (Rf_length(call) > 2) {
      cmp_builtin_args(CDDR(call), cb, cntxt, true);
    }

    PUTCODE(dflt_op);
    PUTLABEL(end_label);
    PUTCODE(SWAP_OP);

    return true;
  }
}

bool cmp_subset_getter_dispatch(int start_op, dfltop dfltop, SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  if (dots_or_missing(call) || has_names(call) || Rf_length(call) < 3) {
    cntxt_stop("cannot compile this expression", cntxt, cb_savecurloc(cb));
    return false;
  } else {

    int ci = PUTCONST(call);
    int end_label = cb_makelabel(cb);

    PUTCODE(DUP2ND_OP, start_op, ci, L(end_label));

    SEXP indices = CDDR(call);
    cmp_indices(indices, cb, cntxt);

    if (dfltop.rank) {
      PUTCODE(dfltop.code, ci, Rf_length(indices));
    } else {
      PUTCODE(dfltop.code, ci);
    }

    PUTLABEL(end_label);
    PUTCODE(SWAP_OP);

    return true;
  }
}

bool inline_subset_getter(SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  if (dots_or_missing(call) || has_names(call) || Rf_length(call) < 3) {
    return cmp_getter_dispatch(STARTSUBSET_OP, DFLTSUBSET_OP, call, cb, cntxt);
  } else {

    int nidx = Rf_length(call) - 2;
    dfltop dfltop;

    if (nidx == 1) {
      dfltop.code = VECSUBSET_OP;
      dfltop.rank = false;
    } else if (nidx == 2) {
      dfltop.code = MATSUBSET_OP;
      dfltop.rank = false;
    } else {
      dfltop.code = SUBSET_N_OP;
      dfltop.rank = true;
    }

    return cmp_subset_getter_dispatch(STARTSUBSET_N_OP, dfltop, call, cb, cntxt);
  }
}

bool inline_subset2_getter(SEXP call, CodeBuffer *cb, CompilerContext *cntxt) {

  if (dots_or_missing(call) || has_names(call) || Rf_length(call) < 3) {
    return cmp_getter_dispatch(STARTSUBSET2_OP, DFLTSUBSET2_OP, call, cb, cntxt);
  } else {

    int nidx = Rf_length(call) - 2;
    dfltop dfltop;

    if (nidx == 1) {
      dfltop.code = VECSUBSET2_OP;
      dfltop.rank = false;
    } else if (nidx == 2) {
      dfltop.code = MATSUBSET2_OP;
      dfltop.rank = false;
    } else {
      dfltop.code = SUBSET2_N_OP;
      dfltop.rank = true;
    }

    return cmp_subset_getter_dispatch(STARTSUBSET2_N_OP, dfltop, call, cb, cntxt);
  }
}

bool cmp_multi_colon(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (!dots_or_missing(e) && Rf_length(e) == 3) {

#define good_type(a) ((TYPEOF(a) == SYMSXP) || (TYPEOF(a) == STRSXP && Rf_length(a) == 1))

    SEXP fun = CAR(e);
    SEXP x = CADR(e);
    SEXP y = CADDR(e);

    if (good_type(x) && good_type(y)) {

      SEXP x_str = PROTECT(Rf_coerceVector(x, STRSXP));
      SEXP y_str = PROTECT(Rf_coerceVector(y, STRSXP));
      SEXP inner = PROTECT(CONS(y_str, R_NilValue));
      SEXP args = PROTECT(CONS(x_str, inner));

      cmp_call_sym_fun(fun, args, e, cb, cntxt);
      UNPROTECT(4); // x_str, y_str, inner, args
      return true;

    } else
      return false;

  } else {
    return false;
  }
}

bool inline_with(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  bool suppress = cntxt->options.suppress_all_undef;
  cntxt->options.suppress_all_undef = true;

  cmp_call_sym_fun(CAR(e), CDR(e), e, cb, cntxt);
  cntxt->options.suppress_all_undef = suppress;
  return true;
}

bool inline_required(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  cntxt->options.suppress_all_undef = true;
  cmp_call_sym_fun(CAR(e), CDR(e), e, cb, cntxt);
  return true;
}

bool inline_colon(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_2(e, cb, COLON_OP, cntxt);
}

bool inline_seq_len(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_1(e, cb, SEQLEN_OP, cntxt);
}

bool inline_seq_along(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_prim_1(e, cb, SEQALONG_OP, cntxt);
}

bool inline_dollar(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (any_dots(e) || Rf_length(e) != 3) {
    cmp_special(e, cb, cntxt);
    return true;
  }

  SEXP arg3 = CADDR(e);
  SEXP sym = arg3;

  // if (is.character(e[[3]]) && Rf_length(e[[3]]) == 1 && e[[3]] != "")
  if (TYPEOF(arg3) == STRSXP && Rf_length(arg3) == 1) {
    const char *str = CHAR(STRING_ELT(arg3, 0));
    if (str[0] != '\0') {
      sym = Rf_installTrChar(STRING_ELT(arg3, 0));
    }
  }

  if (TYPEOF(sym) == SYMSXP) {

    CompilerContext *ncntxt = make_arg_ctx(cntxt);

    cmp(CADR(e), cb, ncntxt, false, true);

    int ci = PUTCONST(e);
    int csi = PUTCONST(sym);

    PUTCODE(DOLLAR_OP, ci, csi);

    if (cntxt->tailcall)
      PUTCODE(RETURN_OP);

    return true;

  } else {
    cmp_special(e, cb, cntxt);
    return true;
  }
}

SEXP inline_simple_internal_call(SEXP e, SEXP def) {

  if (!dots_or_missing(e) && is_simple_internal(def)) {

    SEXP forms = R_ClosureFormals(def);

    SEXP b = R_ClosureBody(def);

    if (TYPEOF(b) == BCODESXP) {
      b = R_BytecodeExpr(b);
    }

    if (TYPEOF(b) == LANGSXP && Rf_length(b) == 2 && CAR(b) == R_BraceSymbol) {
      b = CADR(b);
    }

    SEXP icall = CADR(b);

    SEXP matched_call = PROTECT(eval_match_call(def, e, false));

    // Each CONS() can start the GC. Keep the list protected until the end.
    SEXP args_head = R_NilValue;
    SEXP args_tail = R_NilValue;
    PROTECT_INDEX args_pi;
    PROTECT_WITH_INDEX(args_head, &args_pi);

    SEQ_ALONG(node, CDR(icall)) {
      SEXP n = CAR(node);
      SEXP subst_val = n;

      if (TYPEOF(n) == SYMSXP) {
        bool found = false;

        SEQ_ALONG(m_node, CDR(matched_call)) {
          if (TAG(m_node) == n) {
            subst_val = CAR(m_node);
            found = true;
            break;
          }
        }

        if (!found) {
          SEQ_ALONG(f_node, forms) {
            if (TAG(f_node) == n) {
              subst_val = CAR(f_node);
              break;
            }
          }
        }
      }

      SEXP new_node = CONS(subst_val, R_NilValue);
      if (args_head == R_NilValue) {
        args_head = new_node;
        REPROTECT(args_head, args_pi);
      } else {
        SETCDR(args_tail, new_node);
      }
      args_tail = new_node;
    }

    SEXP inner_call = PROTECT(Rf_lcons(CAR(icall), args_head));
    SEXP final_call = PROTECT(Rf_lang2(InternalSymbol, inner_call));

    UNPROTECT(4); // matched_call, args_head, inner_call, final_call

    return final_call;

  } else {
    return R_NilValue;
  }
}

bool simple_formals(SEXP def) {
  SEXP forms = R_ClosureFormals(def);

  SEQ_ALONG(node, forms) {

    if (TAG(node) == R_DotsSymbol)
      return false;

    SEXP d = CAR(node);

    if (d != R_MissingArg) {
      int type = TYPEOF(d);

      if (type == SYMSXP || type == LANGSXP || type == PROMSXP || type == BCODESXP) {
        return false;
      }
    }
  }
  return true;
}


bool is_simple_internal(SEXP def) {

  if (TYPEOF(def) == CLOSXP && simple_formals(def)) {

    SEXP b = R_ClosureBody(def);

    if (TYPEOF(b) == BCODESXP) {
      b = R_BytecodeExpr(b);
    }

    if (TYPEOF(b) == LANGSXP && Rf_length(b) == 2 && CAR(b) == R_BraceSymbol) {
      b = CADR(b);
    }

    if (TYPEOF(b) == LANGSXP && CAR(b) == InternalSymbol) {
      SEXP icall = CADR(b);
      SEXP ifun = CAR(icall);

      if (TYPEOF(ifun) == SYMSXP) {
        SEXP quoted_ifun = PROTECT(Rf_lang2(R_QuoteSymbol, ifun));
        SEXP inner_call = PROTECT(Rf_lang2(IsBuiltinInternalSymbol, quoted_ifun));
        SEXP outer_call = PROTECT(Rf_lang2(InternalSymbol, inner_call));

        SEXP res = PROTECT(Rf_eval(outer_call, R_BaseEnv));
        bool is_builtin = LOGICAL(res)[0];

        UNPROTECT(4); // res, outer_call, inner_call, quoted_ifun

        if (is_builtin && simple_args(icall, R_ClosureFormals(def))) {
          return true;
        }
      }
    }
  }
  return false;
}

bool simple_args(SEXP icall, SEXP forms) {

  SEQ_ALONG(node, CDR(icall)) {

    SEXP a = CAR(node);

    if (a == R_MissingArg) {
      return false;
    } else if (TYPEOF(a) == SYMSXP) {

      bool found = false;

      SEQ_ALONG(f_node, forms) {
        if (TAG(f_node) == a) {
          found = true;
          break;
        }
      }

      if (!found)
        return false;

    } else {

      int type = TYPEOF(a);
      if (type == LANGSXP || type == PROMSXP || type == BCODESXP) {
        return false;
      }
    }
  }
  return true;
}


bool cmp_simple_internal(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (any_dots(e))
    return false;

  SEXP fun_sym = CAR(e);
  // The value of an active binding has no other reference.
  SEXP def = PROTECT(find_fun_def(fun_sym, cntxt));

  // GNU R gives no signal function to checkCall here, thus no note.
  if (!check_call(def, e, NULL)) {
    UNPROTECT(1); // def
    return false;
  }

  SEXP call = PROTECT(inline_simple_internal_call(e, def));

  if (call == R_NilValue) {
    UNPROTECT(2); // def, call
    return false;
  } else {
    bool res = cmp_dot_internal_call(call, cb, cntxt);
    UNPROTECT(2); // def, call
    return res;
  }
}


bool cmp_dot_internal_call(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  SEXP ee = CADR(e);
  SEXP sym = CAR(ee);

  bool is_builtin = false;

  if (TYPEOF(sym) == SYMSXP) {

    SEXP quoted_sym = PROTECT(Rf_lang2(R_QuoteSymbol, sym));
    SEXP inner_call = PROTECT(Rf_lang2(IsBuiltinInternalSymbol, quoted_sym));
    SEXP outer_call = PROTECT(Rf_lang2(InternalSymbol, inner_call));

    SEXP res = PROTECT(Rf_eval(outer_call, R_BaseEnv));

    if (TYPEOF(res) == LGLSXP && Rf_length(res) > 0) {
      is_builtin = LOGICAL(res)[0];
    }

    UNPROTECT(4);
  }

  if (is_builtin) {
    return cmp_builtin(ee, cb, cntxt, true);
  } else {
    return cmp_special(e, cb, cntxt);
  }
}

bool inline_local(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (Rf_length(e) == 2) {

    SEXP expr = CADR(e);

    SEXP fun_sym = Rf_install("function");
    SEXP inner_call = PROTECT(Rf_lang4(fun_sym, R_NilValue, expr, R_NilValue));

    SEXP outer_call = PROTECT(Rf_lang1(inner_call));

    cmp(outer_call, cb, cntxt, false, true);

    UNPROTECT(2); // outer_call, inner_call
    return true;

  } else
    return false;
}

bool cmp_is(int op, SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (any_dots(e) || Rf_length(e) != 2)
    return cmp_builtin(e, cb, cntxt, false);
  else {

    CompilerContext *s = make_arg_ctx(cntxt);
    cmp(CADR(e), cb, s, false, true);
    PUTCODE(op);

    if (cntxt->tailcall)
      PUTCODE(RETURN_OP);

    return true;
  }
}

bool inline_is_character(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_is(ISCHARACTER_OP, e, cb, cntxt);
}

bool inline_is_complex(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_is(ISCOMPLEX_OP, e, cb, cntxt);
}

bool inline_is_double(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_is(ISDOUBLE_OP, e, cb, cntxt);
}

bool inline_is_integer(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_is(ISINTEGER_OP, e, cb, cntxt);
}

bool inline_is_logical(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_is(ISLOGICAL_OP, e, cb, cntxt);
}

bool inline_is_name(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  // is.name uses the same instruction as is.symbol
  return cmp_is(ISSYMBOL_OP, e, cb, cntxt);
}

bool inline_is_null(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_is(ISNULL_OP, e, cb, cntxt);
}

bool inline_is_object(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_is(ISOBJECT_OP, e, cb, cntxt);
}

bool inline_is_symbol(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {
  return cmp_is(ISSYMBOL_OP, e, cb, cntxt);
}

bool inline_c_call(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  const int nargsmax = 16;

  if (dots_or_missing(CDR(e)) || has_names(e) || Rf_length(e) < 2 || Rf_length(e) > nargsmax + 2)
    return cmp_builtin(e, cb, cntxt, false);
  else {

    CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
    cmp(CADR(e), cb, ncntxt, false, true);
    int nargs = Rf_length(e) - 2;
    if (nargs > 0) {
      ncntxt = make_arg_ctx(cntxt);

      for (SEXP iter = CDDR(e); iter != R_NilValue; iter = CDR(iter)) {
        cmp(CAR(iter), cb, ncntxt, false, true);
      }
    }

    int ci = PUTCONST(e);
    PUTCODE(DOTCALL_OP, ci, nargs);

    if (cntxt->tailcall)
      PUTCODE(RETURN_OP);

    return true;
  }
}

//
// Inlining switch
//

typedef struct {

  SEXP expr;
  const char *name;
  int label;
  bool is_missing;
  bool is_default;
  int next_non_missing;

} SwitchCase;

// returns false if there are multiple defaults
bool preprocess_cases(SEXP cases, SwitchCase *processed, CodeBuffer *cb, bool *has_names) {

  int n_unnamed = 0;
  int n_named = 0;

  SEQ_ALONG(iter, cases) {
    SEXP name = TAG(iter);
    if (name == R_NilValue || strlen(CHAR(PRINTNAME(name))) == 0)
      n_unnamed++;
    else
      n_named++;
  }

  if (n_named == 0 && Rf_length(cases) == 1) {
    n_named = 1;
    *has_names = true;
  } else {
    *has_names = (n_named > 0);
  }

  if (n_unnamed > 1 && n_named > 0) {
    return false;
  }

  // When a missing case is met, a pointer to it in the processed array is stored.
  // Once another non-missing case occurs, the unresolved cases get its next_non_missing
  // set to it and the unresolved array is cleared.
  int n_unresolved = 0;
  SwitchCase **unresolved = (SwitchCase **) arena_alloc(cb->arena, Rf_length(cases), sizeof(SwitchCase *));

  int idx = 0;
  for (SEXP iter = cases; iter != R_NilValue; iter = CDR(iter)) {

    SEXP expr = CAR(iter);
    SEXP name = TAG(iter);

    SwitchCase *current = &(processed[idx]);

    current->expr = expr;

    current->is_missing = (expr == R_MissingArg);
    current->is_default = ((name == R_NilValue) || (strlen(CHAR(PRINTNAME(name))) == 0));


    if (!current->is_missing) {
      current->label = cb_makelabel(cb);
      current->next_non_missing = current->label;
    }

    if (current->is_missing) {
      current->label = -1;
      current->next_non_missing = -1;
      unresolved[n_unresolved] = current;
      n_unresolved++;

    } else if (n_unresolved > 0) {

      for (int i = 0; i < n_unresolved; i++) {
        unresolved[i]->next_non_missing = current->label;
      }

      n_unresolved = 0;
    }

    if (current->is_default) {
      n_unnamed++;
    } else {
      current->name = CHAR(PRINTNAME(name));
      n_named++;
      *has_names = true;
    }

    idx++;
  }

  return true;
}

SEXP resolve_char_labels(Arena *arena, SEXP cases, SwitchCase *processed, int default_label, int **out_labels, int *out_count) {
  int total = Rf_length(cases);
  int n_used = 0;

  const char **used_names = (const char **) arena_alloc(arena, total + 1, sizeof(const char *));
  int *jumps_arr = (int *) arena_alloc(arena, total + 1, sizeof(int));

  int char_default_target = default_label;

  for (int i = 0; i < total; i++) {
    if (processed[i].is_default) {
      if (char_default_target == default_label) {
        char_default_target = (processed[i].next_non_missing == -1) ? default_label : processed[i].next_non_missing;
      }
    } else {
      bool matches = false;
      for (int j = 0; j < n_used; j++) {
        if (strcmp(processed[i].name, used_names[j]) == 0) {
          matches = true;
          break;
        }
      }
      if (!matches) {
        used_names[n_used] = processed[i].name;
        jumps_arr[n_used] = (processed[i].next_non_missing == -1) ? default_label : processed[i].next_non_missing;
        n_used++;
      }
    }
  }

  used_names[n_used] = "";
  jumps_arr[n_used] = char_default_target;
  n_used++;

  SEXP names_sexp = PROTECT(Rf_allocVector(STRSXP, n_used));
  for (int i = 0; i < n_used; i++) {
    SET_STRING_ELT(names_sexp, i, Rf_mkChar(used_names[i]));
  }

  *out_labels = jumps_arr;
  *out_count = n_used;

  UNPROTECT(1); // names_sexp
  return names_sexp;
}

int *resolve_num_labels(Arena *arena, SEXP cases, SwitchCase *processed, int miss_label, int default_label, int *out_count) {
  int total = Rf_length(cases);
  *out_count = total + 1;

  int *jumps_arr = (int *) arena_alloc(arena, *out_count, sizeof(int));

  for (int i = 0; i < total; i++) {
    jumps_arr[i] = processed[i].is_missing ? miss_label : processed[i].label;
  }

  jumps_arr[total] = default_label;

  return jumps_arr;
}

bool inline_switch(SEXP e, CodeBuffer *cb, CompilerContext *cntxt) {

  if (Rf_length(e) < 2 || any_dots(e))
    return cmp_special(e, cb, cntxt);
  else {

    SEXP expr = CADR(e);
    SEXP cases = CDDR(e);
    int end_label = -1;

    if (!cntxt->tailcall)
      end_label = cb_makelabel(cb);

    if (Rf_length(cases) < 1) {
      notify_no_switch_cases(cntxt, cb_savecurloc(cb));
    }

    SwitchCase *processed_cases = (SwitchCase *) arena_alloc(cntxt->arena, Rf_length(cases), sizeof(SwitchCase));

    bool has_names = false;
    bool okay = preprocess_cases(cases, processed_cases, cb, &has_names);

    if (!okay) {
      notify_multiple_switch_defaults(cntxt, cb_savecurloc(cb));
      cmp_special(e, cb, cntxt);
      return true;
    }

    CompilerContext *ncntxt = make_non_tail_call_ctx(cntxt);
    cmp(expr, cb, ncntxt, false, true);

    int call_idx = PUTCONST(e);

    int names_idx = -1;
    int null_idx = -1;
    int char_count = 0;
    int *char_labels_c = NULL;

    int default_label = cb_makelabel(cb);

    if (has_names) {
      SEXP names_sexp = PROTECT(resolve_char_labels(cntxt->arena, cases, processed_cases, default_label, &char_labels_c, &char_count));
      names_idx = PUTCONST(names_sexp);
      UNPROTECT(1); // names_sexp
    } else {
      null_idx = PUTCONST(R_NilValue);
    }

    bool any_miss = false;
    int miss_label = -1;

    for (int i = 0; i < Rf_length(cases); i++)
      if (processed_cases[i].is_missing) any_miss = true;

    if (any_miss)
      miss_label = cb_makelabel(cb);

    int int_count = 0;
    int *int_labels_c = resolve_num_labels(cntxt->arena, cases, processed_cases, miss_label, default_label, &int_count);

    PUTCODE(SWITCH_OP, call_idx);

    int char_pos = -1;

    if (has_names) {
      PUTCODE(names_idx);
      char_pos = cb->code_count;
      PUTCODE(0);
    } else {
      PUTCODE(null_idx);
      char_pos = cb->code_count;
      PUTCODE(null_idx);
    }

    int int_pos = cb->code_count;

    PUTCODE(0);
    cb_putswitch(cb, int_labels_c, int_count, int_pos, char_labels_c, char_count, char_pos);

    if (any_miss) {

      PUTLABEL(miss_label);
#if RDEVEL_COMPILER
      // switch(1, ) signals the error; a user-defined stop() might return
      // (PR#19425)
      SEXP one = PROTECT(Rf_ScalarReal(1));
      SEXP miss_call = PROTECT(Rf_lang3(Rf_install("switch"), one, R_MissingArg));
      cmp_special(miss_call, cb, cntxt);
      UNPROTECT(2); //one, miss_call
#else
      SEXP inner = PROTECT(Rf_mkString("empty alternative in numeric switch"));
      SEXP stop_call = PROTECT(Rf_lang2(Rf_install("stop"), inner));
      cmp(stop_call, cb, cntxt, false, true);
      UNPROTECT(2); //inner, stop_call
#endif
    }

    PUTLABEL(default_label);
    PUTCODE(LDNULL_OP);

    if (cntxt->tailcall) {
      PUTCODE(INVISIBLE_OP, RETURN_OP);
    } else {
      PUTCODE(GOTO_OP, L(end_label));
    }

    for (int i = 0; i < Rf_length(cases); i++) {
      if (!processed_cases[i].is_missing) {

        PUTLABEL(processed_cases[i].label);
        cmp(processed_cases[i].expr, cb, cntxt, false, true);

        if (!cntxt->tailcall) {
          PUTCODE(GOTO_OP, L(end_label));
        }
      }
    }

    if (!cntxt->tailcall)
      PUTLABEL(end_label);


    return true;
  }
}

#pragma endregion
