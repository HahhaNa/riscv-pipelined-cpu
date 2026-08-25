# RV32 emulator

An interpreting emulator for RV32 assembly, with a gdb-style prompt: single step, continue,
breakpoints by source line, register and memory dumps. The skeleton — parser, memory model,
RV32I execution loop, `linenoise` prompt — came with the course. Two pieces of work were
added on top.

## `m-extension/` — adding M to the ISA

The skeleton shipped with `MUL` only. `MULHU`, `REM` and `REMU` were added end to end: token,
opcode, operand parsing, and execution. The M extension is mostly a lesson in the edge cases
the spec pins down and C does not:

- `MULHU` needs the *upper* 32 bits of a 32×32 unsigned product, so both operands widen to
  `uint64_t` before multiplying and the result is shifted down — doing it in 32 bits silently
  discards the only part you wanted.
- Division by zero does not trap. `REM` and `REMU` return the dividend unchanged.
- `REM` of `INT32_MIN % -1` is defined to be 0. In C that expression is undefined behaviour
  and overflows on x86, so it has to be special-cased before the `%` ever runs.

```bash
make
./obj/emulator test_assembly/test_MULHU.txt
```

`test_assembly/` has one program per instruction — including `MUL`, as a control — each
computing a value whose expected result is known, so the register dump can be checked
against it.

## `optimization/` — making it faster

Same emulator, instrumented with `clock()` around the execution loop, then optimised, so the
two binaries can be run back to back on the same workload and compared.

`benchmark.txt` is the workload: an inner loop counting to `0x7FFFFFFF`, run three times over.
It is deliberately branch-and-decode bound, which is where an interpreter spends its time.

What changed in `emulator_optimized.cpp`:

- **Register name lookup** was a chain of 32 sequential `streq` calls, so `t6` cost 32 string
  comparisons. Replaced with a table walked in one loop.
- **Load dispatch** did the work twice — one `switch` to decide the width, a bounds check,
  then a second `switch` on the same value to do the read. Collapsed into a single dispatch
  that jumps straight to the case, each doing its own bounds check and returning directly.
- **Interactive I/O removed from the hot path.** The baseline printed the next instruction and
  read from the prompt on every step; under `c` that work is wasted. The optimised build
  hard-wires continue mode and drops the per-instruction printing.
- Register file and mirror are zero-initialised rather than left as whatever was on the stack.

```bash
make          # builds both, then runs each on benchmark.txt
```

Each binary prints its own wall-clock duration on exit.

## Notes

`linenoise.hpp` is a third-party single-header line editor (BSD-2-Clause), vendored by the
course skeleton and kept here so the emulator builds standalone.

Both directories are self-contained copies rather than a shared source tree — that is how the
assignments were laid out, and keeping them separate makes the before/after diff readable.
