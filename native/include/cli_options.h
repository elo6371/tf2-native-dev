// native/include/cli_options.h
// G0-1a cut 1 (2026-11-27, branch task/g0-1a off 14748034).
//
// WHY THIS FILE EXISTS
//   The argument chain in main.cpp is 143 else-if arms over 5,100..5,701 and MSVC
//   refused to compile it at 128 arms (C1061). The chain is a pure dispatch over
//   mutually exclusive switches, so the arms are being moved into a table
//   (G0-1-DESIGN.md sections 1.1-1.4).
//
// WHAT CUT 1 IS, AND IS NOT
//   This cut adds the TYPES and the TABLE. Nothing calls the table yet: main.cpp,
//   main_cli.h and the dispatch chain are untouched, so the product's behaviour is
//   unchanged by construction. Cut 2 replaces main.cpp:4593 (parseFeatureArgument)
//   and main.cpp:5710 (dispatchValueLessSwitch) with a switch over the matched row's
//   slot, and needs a build window plus a byte-identical capture-sequence check
//   before it may land.
//
// ARITY IS DERIVED, NOT INVENTED
//   arity is mechanically derived from each arm's own body in main.cpp (does the arm
//   read arguments[i + 1] / arguments[++i] / i + 1 < argumentCount?) by
//   .scratch/gen_cli_options.py. The derivation is a claim, not a decision: cut 2
//   must re-check it against G0-1-OPTION-INVENTORY.md before any handler reads it.
//   valueType and refusal are the chain's defaults until that review.

#pragma once

#include <cstddef>
#include <cstdint>

namespace tf2::native::cli {

// Zero: the switch stands alone; a "=value" suffix is REFUSED, not accepted.
// One:  the switch takes exactly one argument, from the next argv slot.
enum class Arity : std::uint8_t { kZero, kOne };

// What the handler must produce, not how it is spelled.
enum class ValueType : std::uint8_t {
  kSwitch,
  kOnOff,
  kEnum,
  kInt,
  kUInt,
  kDouble,
  kPath,
  kText,
  kPointList,
  kWxH,
  kRange,
};

// The product refuses four different ways today and the difference is load-bearing
// for every gate that reads an exit code (G0-1-DESIGN.md section 1.2).
enum class Refusal : std::uint8_t {
  kNone,
  kFatalParse,   // OutputDebugStringW + return 13 during the loop
  kFatalAfter,   // counted during the loop, turned into return 13 after it
  kCounted,      // counted, never fatal
  kTraceOnly,    // writes a rejected line to the trace and carries on
};

// One row per long switch the product understands. A row never parses a value.
struct OptionSpec {
  const wchar_t* name;   // includes the leading "--"
  Arity arity;
  ValueType valueType;
  Refusal refusal;
};

// The table, sorted by name. Both functions return nullptr when the name is not
// a known switch; findOption does not do prefix matching.
const OptionSpec* optionTable();
std::size_t optionCount();
const OptionSpec* findOption(const wchar_t* name);

}  // namespace tf2::native::cli
