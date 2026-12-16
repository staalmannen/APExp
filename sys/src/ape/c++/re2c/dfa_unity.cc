// ***WHY SIX OF re2c's SOURCES ARE COMPILED AS ONE TRANSLATION UNIT.***
//
// `eccp' passes `--instantiate local', which is the only EDG mode that
// emits anything at all without a prelinker -- and it gives every
// instantiation INTERNAL linkage.  re2c's determinization cluster uses
// the other idiom: a template DEFINED in a `.cc', with an EXPLICIT
// INSTANTIATION DEFINITION beside it,
//
//     src/dfa/closure.cc:57
//       template void tagged_epsilon_closure<pdetctx_t>(pdetctx_t&);
//
// and the call in ANOTHER file, `src/dfa/determinization.cc:61`, which
// sees only a declaration.  Under `local' that explicit instantiation
// is `static', so the call finds nothing:
//
//   _ZN4re2c22tagged_epsilon_closureINS_16determ_context_tINS_10phistory_tEEEEEvRT_
//   _ZN4re2c10find_stateINS_16determ_context_tINS_10phistory_tEEEEEvRT_
//
// ***THIS IS THE DOCUMENTED COST OF `--instantiate local' ARRIVING IN A
// NEW SHAPE.***  `sys/src/ape/c++/unrar/mkfile' and CLAUDE.md both name
// the cost as "a template's static data member or a static local stops
// being one object" -- a SILENT one.  This is the loud one, and it was
// not predicted: *an explicit instantiation definition in another TU
// stops being a definition at all.*
//
// ---- WHY A UNITY TU AND NOT A HEADER MOVE ---------------------------
//
// The standard fix is to put the template definitions in a header, and
// it would work -- but `tagged_epsilon_closure' and `find_state' each
// call a dozen file-local helpers, so "move the definition" means
// moving most of two files and changing upstream substantially.
//
// One translation unit gets the same property -- *the definition is
// visible where it is used, so each instantiation is local to the TU
// that needs it* -- and changes no upstream line.  Every one of these
// six files carries explicit instantiation definitions (the only six
// in re2c, measured), and they instantiate for each other.
//
// **Each is still compiled EXACTLY ONCE**: the six are dropped from
// `OFILES' and this file replaces them, so there are no duplicate
// definitions and nothing leans on `-C'/DUPOK to hide one.  *That is
// the difference between this and `#include'ing them from
// `determinization.cc' while leaving them in the object list*, which
// would have duplicated every non-template function in them and made
// the link depend on a flag whose own documentation warns it can hide
// two different functions with one name.
//
// ---- WHAT THE HOST CAN AND CANNOT SAY -------------------------------
//
// `cxxapp-host.sh re2c' compiles this with g++, which has COMDAT and
// would link either way -- so **the host confirms the mechanical
// prerequisite and not the fix**: that the six have no clashing
// file-local names, no duplicate definitions and no include-order
// dependency.  Whether the undefined symbols go away is the VM's to
// say.

#include "src/dfa/closure.cc"
#include "src/dfa/find_state.cc"
#include "src/dfa/determinization.cc"
#include "src/dfa/tcmd.cc"
#include "src/debug/dump_dfa.cc"
#include "src/debug/dump_dfa_tree.cc"
