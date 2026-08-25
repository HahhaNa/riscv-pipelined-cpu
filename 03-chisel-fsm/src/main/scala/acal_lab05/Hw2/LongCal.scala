package acal_lab05.Hw2

import chisel3._
import chisel3.util._

class LongCal extends Module{
    val io = IO(new Bundle{
        val key_in = Input(UInt(4.W))
        val value = Output(Valid(UInt(32.W)))
    })

    //please implement your code below
    io.value.valid := false.B
    io.value.bits := 0.U

    // Wire declarations for input type detection
    val operator = WireDefault(false.B)
    val equal = WireDefault(false.B)
    val leftParen = WireDefault(false.B)
    val rightParen = WireDefault(false.B)
    val minus = WireDefault(false.B)

    val in_buffer = io.key_in

    // Condition values
    operator := io.key_in === 10.U || io.key_in === 11.U  // '+' or '-'
    equal := io.key_in === 15.U                           // '='
    leftParen := io.key_in === 13.U                       // '('
    rightParen := io.key_in === 14.U                      // ')'
    minus := io.key_in === 11.U                           // '-'

    
    // State
    val sIdle :: sSrc1 :: sOp :: sSrc2 :: sEqual :: Nil = Enum(5)
    
    val add = 0.U
    val sub = 1.U

    // State registers
    val state = RegInit(sIdle)
    val nextState = WireDefault(state)
    val hasResult = RegInit(false.B)  // Tracks if we have an accumulated result

    // Registers
    val src1 = RegInit(0.S(32.W))     // 1st operand
    val src2 = RegInit(0.S(32.W))     // 2nd operand
    val op = RegInit(0.U(1.W))        // Operation type
    val result = RegInit(0.S(32.W))   // Sum result
    
    // Flags for sign
    val expectNegative = RegInit(false.B)  // Flag after seeing '('
    val inNegative = RegInit(false.B)      // Flag when processing negative number
    val src1IsNeg = RegInit(false.B)       // Flag for src1 being negative
    val src2IsNeg = RegInit(false.B)       // Flag for src2 being negative

    val actualSrc1 = Mux(src1IsNeg, -src1, src1)
    val actualSrc2 = Mux(src2IsNeg, -src2, src2)

    // FSM State Transitions
    switch(state) {
        is(sIdle) {
            when(leftParen) {
                expectNegative := true.B
            }
            src1 := 0.S
            nextState := sSrc1
        }
        is(sSrc1) {
            when(leftParen) {
                expectNegative := true.B
            }.elsewhen(rightParen) {
                when(src1IsNeg) {
                    src1 := actualSrc1
                    src1IsNeg := false.B
                }
                inNegative := false.B
            }.elsewhen(expectNegative && minus) {
                src1IsNeg := true.B
                expectNegative := false.B
            }.elsewhen(operator) {
                nextState := sOp
                op := io.key_in - 10.U
                when(!hasResult) {
                    result := actualSrc1
                    src1IsNeg := false.B
                    hasResult := true.B
                }
            }.elsewhen(equal) {
                nextState := sEqual
                when(!hasResult) {
                    result := actualSrc1
                    src1IsNeg := false.B
                    hasResult := true.B
                }
            }
        }
        is(sOp) {
             when(leftParen) {
                expectNegative := true.B
            }
            nextState := sSrc2
            src2 := 0.S
        }
        is(sSrc2) {
            when(leftParen) {
                expectNegative := true.B
            }.elsewhen(rightParen) {
                when(src2IsNeg) {
                    src2 := actualSrc2
                    src2IsNeg := false.B
                }
                inNegative := false.B
                expectNegative := false.B
                when(operator || equal) {
                    when(op === add) {
                        result := result + src2
                    }.otherwise {
                        result := result - src2
                    }
                    src2 := 0.S
                    when(operator) {
                        op := io.key_in - 10.U
                        nextState := sOp
                    }.otherwise {
                        nextState := sEqual
                    }
                }
            }.elsewhen(expectNegative && minus) {
                src2IsNeg := true.B
                expectNegative := false.B
            }.elsewhen(operator || equal) {
                when(op === add) {
                    result := result + actualSrc2
                } .otherwise {
                    result := result - actualSrc2
                }
                hasResult := true.B

                src2 := 0.S

                when(operator) {
                    nextState := sOp
                    op := io.key_in - 10.U
                }.otherwise {
                    nextState := sEqual
                }

                src2IsNeg := false.B
            }
        }
        is(sEqual) {
            nextState := sIdle
            src1 := 0.S
            src2 := 0.S
            op := 0.U
            hasResult := false.B
            src1IsNeg := false.B
            src2IsNeg := false.B
            expectNegative := false.B
            inNegative := false.B
        }
    }

    // Update State to NextState
    state := nextState


    // Number composition logic for src1 and src2
    when(nextState === sSrc1 && in_buffer < 10.U) {
        src1 := ((src1.asUInt << 3.U) + (src1.asUInt << 1.U) + in_buffer).asSInt
    }
    
    when(nextState === sSrc2 && in_buffer < 10.U) {
        src2 := ((src2.asUInt << 3.U) + (src2.asUInt << 1.U) + in_buffer).asSInt
    }

    // Store operation type
    when(nextState === sOp && operator) {
        op := in_buffer - 10.U
        hasResult := true.B
    }

    // printf("State: %d, Input: %d, Result: %d, src1: %d, src2: %d, op: %d, hasResult: %b\n", 
    //     state, io.key_in, result, src1, src2, op, hasResult)

    // Set output values
    io.value.valid := state === sEqual
    io.value.bits := result.asUInt
}