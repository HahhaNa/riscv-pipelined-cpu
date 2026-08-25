# RISC-V processors and DNN workload analysis

Four projects from a computer architecture lab course, spring 2025. They run from the
microarchitecture up: a pipelined RISC-V core, the emulator used to check it, the sequential
logic that leads up to it, and the model analysis that motivates the whole exercise.

| | Project | |
|---|---|---|
| 01 | [**Pipelined RV32I CPU**](01-pipelined-cpu) | Five-stage core in Chisel with hardware data-hazard interlocks and branch flush |
| 02 | [**RV32 emulator**](02-rv32-emulator) | RV32I interpreter in C++, extended with the M extension, then profiled and optimised |
| 03 | [**Chisel state machines**](03-chisel-fsm) | Sequential circuits, including a hardware expression calculator with operator precedence and nested parentheses |
| 04 | [**DNN model analysis**](04-dnn-model-analysis) | Parameter and activation memory, FLOPs and ONNX graph rewriting, in Python and libtorch |

Each directory has a README covering what it does, which parts I wrote, and how to build and
run it.

## Attribution

The labs were built on skeletons provided by the course: datapath modules, stage registers,
memory models, the emulator's parser and execution loop, testbenches and ONNX helper scripts.
Those are the course's work. What each README lists as implemented is mine.

Two of these labs were done in repositories shared with a project group. Only my own
contributions are reproduced here.

## Environment

Developed in the course's Docker workspace, which pins the toolchain: JDK 11, sbt,
Chisel 3.4.4, Verilator, the RISC-V GNU toolchain, and PyTorch with libtorch. Nothing here
vendors its dependencies, so building outside that container means supplying those versions
yourself.
