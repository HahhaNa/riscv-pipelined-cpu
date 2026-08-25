# Pipelined RV32I CPU

A RISC-V RV32I processor in Chisel, five stages deep — IF, ID, EXE, MEM, WB — with a stage
register between each pair, hardware interlocks for data hazards, and branch resolution in
EXE with a flush on mispredict.

The course supplied the datapath modules, stage registers, memory interface and the test
harness. The controller was a stub that decoded one branch condition and left every hazard
signal tied low. Everything below is what was added.

## Instruction decode

`Controller.scala` decodes the full RV32I opcode set — `OP`, `OP_IMM`, `LOAD`, `STORE`,
`BRANCH`, `LUI`, `AUIPC`, `JAL`, `JALR` — into immediate format, ALU operation, operand
selects, register write enable, memory read/write and writeback source.

Because the pipeline holds five instructions at once, the controller decodes from five
different instruction registers simultaneously: `ID_Inst` drives immediate select, `EXE_Inst`
drives the ALU and branch logic, `MEM_Inst` drives the data memory, `WB_Inst` drives
writeback. A single opcode field is not enough — each signal has to be derived from the stage
where it is consumed.

Two encoding details carry most of the table:

- `OP_IMM` normally ignores `funct7`, so the ALU select is built from `funct3` alone — except
  `funct3 = 101`, where `SRLI` and `SRAI` are distinguished only by `funct7[5]`. That one case
  has to reach for `funct7` while the rest of OP-IMM must not.
- Everything that is not arithmetic still needs the adder: loads and stores for
  `base + offset`, branches and `JAL` for `PC + imm`, `JALR` for `rs1 + imm`. They all select
  `ADD` and differ only in what feeds the two operands.

## Control hazards

Branches resolve in EXE, three stages after the fetch that already speculated past them. The
frontend predicts not-taken by fetching `PC + 4`, so the controller computes:

- `E_En` — whether the instruction in EXE can redirect control flow at all: `BRANCH`, `JAL`
  or `JALR`.
- `E_Branch_taken` — for branches, `funct3` selected against the two comparator outputs
  (`BEQ`/`BNE` from `BrEq`, the four inequalities from `BrLT`); for jumps, unconditionally
  true.
- `Predict_Miss` — a taken control-flow instruction whose computed target does not match the
  PC already fetched. That raises `Flush_BH`, which clears the ID and EXE stage registers so
  the two wrongly-fetched instructions are annulled instead of retiring.

## Data hazards

The interlock is built from explicit per-opcode operand-usage tables rather than from the
control signals, because "writes a register" and "reads a register" are not the same question
as "what does this instruction do":

- `is_D_use_rs1` / `is_D_use_rs2` — does the instruction in ID actually read that source?
  `LUI`, `AUIPC` and `JAL` read neither; `STORE` and `BRANCH` read both but write nothing.
- `is_E_use_rd` / `is_M_use_rd` / `is_W_use_rd` — does the instruction in EXE, MEM or WB have
  a pending write to a register?

A hazard is a match between a source in ID and a pending destination in any of the three
stages ahead, with `rd = x0` excluded — x0 is hardwired to zero, so a write to it is not a
dependency and treating it as one would stall constantly on `nop`.

On a hazard the controller raises `Stall_WB_ID_DH` and `Flush_WB_ID_DH` together: IF and ID
hold their contents, and EXE is fed a bubble, so the dependent instruction waits in ID while
the producer drains toward writeback. `PiplinedCPU.scala` wires those into every stage
register's `Stall` and `Flush` input.

Forwarding was the bonus and is not implemented — the interlock stalls where a forwarding
path would have covered the gap. Correct, and slower.

## Verifying it

The test program in `src/main/resource/inst.asm` is a `riscv-tests`-style program: it zeroes
all 32 registers, then runs an array-sum loop whose body is deliberately back-to-back
dependent —

```
slli t4,t2,0x2
add  t4,t4,t0
lw   t5,0(t4)
add  t3,t3,t5
```

— four instructions with a true dependency on every step, and no `nop` padding anywhere. That
is the point of the exercise: an earlier version of this CPU had no interlock and needed five
`nop`s between dependent instructions to get the same program to run. Deleting them is the
proof the hardware handles it.

```bash
sbt 'Test/runMain acal_lab09.topTest'
```

The harness prints, every cycle, all five stage PCs with the instruction in flight, the EXE
operands and ALU output, the MEM address and data, the WB destination and value, and the
flush/stall lines — so the pipeline can be read straight down the log and a stall watched as
it propagates. At the end it dumps all 32 registers.

Swapping in another program means replacing the `inst.asm` / `inst.hex` / `data.hex` triple in
`src/main/resource/`. The assembler that produces the `.hex` files, and the `riscv-tests`
harness the course used to generate the larger suites, are separate projects and are not
included here.

To emit Verilog:

```bash
./build.sh acal_lab09 top
```

Requires JDK 8 or 11, sbt, and Verilator for the simulation backend.

## Attribution

Datapath, stage registers, memory interface and test harness are course material. The
controller and the hazard wiring in `PiplinedCPU.scala` are mine. This lab was done in a
repository shared with a project group; only my own work is reproduced here.
