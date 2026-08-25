# Chisel state machines

Five sequential circuits, in rough order of how much state they have to keep. All of them take
a 4-bit keypad-style input and are driven by an `iotesters` testbench.

## `Hw2/CpxCal.scala` — expression calculator

The one worth reading. A keypad calculator that evaluates infix expressions with `+`, `-`,
`*`, operator precedence and nested parentheses — in hardware, with no software behind it.

It is the shunting-yard algorithm built out of registers:

- an **operator stack** and a **paren-depth stack** for the infix-to-postfix conversion
- an input **token queue** and a **postfix queue** between the two phases
- a **calculation stack** for evaluating the postfix form

and four state machines layered on top: a top-level `Idle → Input → Parse → Evaluate`, a
parser sub-FSM with eight states, an evaluator sub-FSM, and a small instruction FSM that
sequences the multi-cycle stack operations. Every push and pop is a cycle, so anything that
would be a loop in software becomes a state that re-enters itself until a counter drains.

Everything is bounded at elaboration time — 64 input tokens, 32 operators, 32 paren depth, 32
calculation depth. There is no heap to grow into; the depth limit is the hardware.

## `Hw2/LongCal.scala` — multi-digit calculator

The step before `CpxCal`: multi-digit operands and unary minus, left-to-right evaluation with
no precedence. A five-state FSM (`Idle → Src1 → Op → Src2 → Equal`) that accumulates digits
into an operand register as `acc * 10 + digit`.

## `Hw2/NegIntGen.scala` — signed operand entry

Small, and the reason the two calculators above stay readable: it turns a keypad digit stream
into a signed 32-bit value, handling the leading minus separately from the digits.

## `Hw3/NumGuess.scala` + `Hw3/PRNG.scala` — 1A2B in hardware

The number-guessing game. `PRNG` is a 16-bit Fibonacci LFSR (taps at 15, 13, 12, 10) driven
into a generator FSM that draws four digits and rejects any draw with a repeat, retrying up to
20 times — plus a 100-entry history so the same puzzle is not served twice.

`NumGuess` scores a guess against the puzzle: A for right digit in the right place, B for
right digit in the wrong place. The scoring is a twelve-state walk (`CheckA0..A3`, then
`CheckB0..B3`) because comparing four digits against four digits is sixteen comparisons, and
spending a cycle on each keeps the combinational path short.

## `Hw1/TrafficLight_p.scala` — traffic light with a pedestrian button

A six-state controller for a two-way junction plus a pedestrian crossing. The interesting
part is not the light sequence, it is that the button can arrive mid-phase: the FSM saves the
interrupted state in `returnState`, runs the pedestrian phase, and resumes exactly where it
left off — and the countdown reload picks its duration from where it is returning to, so a
phase interrupted at the yellow does not come back with a green's worth of time on the clock.

## Running it

Each testbench is a `PeekPokeTester` with its own `App` entry point:

```bash
sbt 'Test/runMain acal_lab05.Hw2.CpxCalTest'
sbt 'Test/runMain acal_lab05.Hw2.LongCalTest'
sbt 'Test/runMain acal_lab05.Hw1.TrafficLight_pTest'
```

`NumGuessTest` is interactive — it generates a puzzle, then reads your guesses from stdin and
prints the A/B score the hardware computed for each one, until you get 4A:

```bash
sbt 'Test/runMain acal_lab05.Hw3.NumGuessTest'
```

To emit Verilog for one module:

```bash
./build.sh acal_lab05.Hw2 CpxCal
```

## Attribution

`Hw1`, `Hw2` and `Hw3` are mine. `Lab1` is the course's worked example, kept because
`TrafficLight_p` builds on its `Counter` and `SevenSeg`. The testbenches came with the course,
except `Hw1/TrafficLight_pTest` and `Hw2/CpxCalTest`, which I wrote.

Chisel 3.4.4 on Scala 2.12, JDK 8 or 11.
