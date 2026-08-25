package acal_lab05.Hw2

import chisel3._
import chisel3.util._

class CpxCal extends Module{
    val io = IO(new Bundle{
        val key_in = Input(UInt(4.W))
        val value = Output(Valid(UInt(32.W)))
    })

    // Constants for maximum (add more maybe)
    val maxInputTokens = 64
    val maxOperatorCount = 32
    val maxParenDepth = 32
    val maxNegativeOps = 16
    val maxCalcDepth = 32
    val maxValueWidth = 32

    val inputTokenWidth = log2Ceil(maxInputTokens + 1)
    val calcStackWidth = log2Ceil(maxCalcDepth + 1)
    val tokenWidth = 4
    val parenDepthWidth = log2Ceil(maxParenDepth + 1)
    val negativeOpsWidth = log2Ceil(maxNegativeOps + 1)

    // Operator stack
    val opStack = Reg(Vec(maxOperatorCount, UInt(tokenWidth.W)))
    val opSP = RegInit(0.U(log2Ceil(maxOperatorCount + 1).W))
    val opStackEmpty = opSP === 0.U
    val opStackFull = opSP === maxOperatorCount.U
    val opStackTop = Mux(opStackEmpty, 0.U, opStack(opSP - 1.U))
    
    // depth stack (parentheses tracking)
    val depthStack = Reg(Vec(maxNegativeOps, UInt(parenDepthWidth.W)))
    val depthSP = RegInit(0.U(negativeOpsWidth.W))
    val depthStackEmpty = depthSP === 0.U
    val depthStackTop = Mux(depthStackEmpty, 0.U, depthStack(depthSP - 1.U))
    
    // Calculation stack
    val calcStack = Reg(Vec(maxCalcDepth, UInt(maxValueWidth.W)))
    val calcSP = RegInit(0.U(calcStackWidth.W))
    val calcStackEmpty = calcSP === 0.U
    val calcStackTop = Mux(calcStackEmpty, 0.U, calcStack(calcSP - 1.U))

    // Queue(FIFO) for input tokens
    val tokenQueue = Reg(Vec(maxInputTokens, UInt(tokenWidth.W)))
    val queueHead = RegInit(0.U(inputTokenWidth.W))
    val queueTail = RegInit(0.U(inputTokenWidth.W))
    val queueSize = Mux(queueTail >= queueHead, queueTail - queueHead, 
                    maxInputTokens.U - queueHead + queueTail)
    val queueEmpty = queueSize === 0.U
    val queueFront = Mux(queueEmpty, 0.U, tokenQueue(queueHead))

    // Queue for postfix tokens
    val postfixQueue = Reg(Vec(maxInputTokens, UInt(tokenWidth.W)))
    val postfixHead = RegInit(0.U(inputTokenWidth.W))
    val postfixTail = RegInit(0.U(inputTokenWidth.W))
    val postfixSize = Mux(postfixTail >= postfixHead, postfixTail - postfixHead,
                    maxInputTokens.U - postfixHead + postfixTail)
    val postfixEmpty = postfixSize === 0.U
    val postfixIterator = RegInit(0.U(inputTokenWidth.W))
    val postfixCurrent = Mux(postfixIterator < postfixSize, 
                            postfixQueue((postfixHead + postfixIterator) % maxInputTokens.U), 0.U)
    
    // Stack operation functions
    def pushOpStack(value: UInt): Unit = {
        when(opSP < maxOperatorCount.U) {
        opStack(opSP) := value
        opSP := opSP + 1.U
        }
    }
    
    def popOpStack(): Unit = {
        when(opSP > 0.U) {
        opSP := opSP - 1.U
        }
    }
    
    def pushDepthStack(value: UInt): Unit = {
        when(depthSP < maxNegativeOps.U) {
        depthStack(depthSP) := value
        depthSP := depthSP + 1.U
        }
    }
    
    def popDepthStack(): Unit = {
        when(depthSP > 0.U) {
        depthSP := depthSP - 1.U
        }
    }
    
    def pushCalcStack(value: UInt): Unit = {
        when(calcSP < maxCalcDepth.U) {
        calcStack(calcSP) := value
        calcSP := calcSP + 1.U
        }
    }
    
    def popCalcStack(): Unit = {
        when(calcSP > 0.U) {
        calcSP := calcSP - 1.U
        }
    }
    
    def enqueueToken(value: UInt): Unit = {
        when(queueSize < (maxInputTokens-1).U) {
        tokenQueue(queueTail) := value
        queueTail := (queueTail + 1.U) % maxInputTokens.U
        }
    }
    
    def dequeueToken(): Unit = {
        when(queueSize > 0.U) {
        queueHead := (queueHead + 1.U) % maxInputTokens.U
        }
    }
    
    def clearTokenQueue(): Unit = {
        queueHead := 0.U
        queueTail := 0.U
    }
    
    def enqueuePostfix(value: UInt): Unit = {
        when(postfixSize < (maxInputTokens-1).U) {
        postfixQueue(postfixTail) := value
        postfixTail := (postfixTail + 1.U) % maxInputTokens.U
        }
    }
    
    def clearPostfixQueue(): Unit = {
        postfixHead := 0.U
        postfixTail := 0.U
    }

    // Counters for expression parsing
    val operatorCount = RegInit(0.U(inputTokenWidth.W))
    val operandCount = RegInit(0.U(inputTokenWidth.W))
    val isNumberPending = RegInit(false.B)
    val nestingDepth = RegInit(0.U(10.W))

    // Token constants
    val digit0 :: digit1 :: digit2 :: digit3 :: digit4 :: digit5 :: digit6 :: digit7 :: digit8 :: digit9 :: opAdd :: opSub :: opMul :: lParen :: rParen :: opEquals :: Nil = Enum(16)
    val numTerminator = WireInit(lParen)
    val exprTerminator = WireInit(opEquals)

    // State definitions
    val stateIdle :: stateInput :: stateParse :: stateEvaluate :: Nil = Enum(4)
    val currentState = RegInit(stateIdle)

    // Parser substates
    val parseIdle :: parseNextToken :: parseLeftParen :: parseAddSub :: parseMult :: parseRightParen :: parseEquals :: parseNumber :: Nil = Enum(8)
    val parseState = RegInit(parseIdle)

    // Evaluator substates
    val evalIdle :: evalGetRight :: evalGetLeft :: evalCompute :: Nil = Enum(4)
    val evalState = RegInit(evalIdle)

    // Instruction states for parsing
    val instWait :: instFinishNumber :: instCheckParenDepth :: instFlushOperatorsT :: instStartParenGroup :: Nil = Enum(5)
    val instPushOperator = 5.U(3.W)
    val instPushZero = 6.U(3.W)
    val instPushTerminator = 7.U(3.W)
    val instFlushOperatorsF = 5.U(4.W)
    val instTransferOps = 6.U(4.W)
    val instCheckParenDepth2 = 7.U(4.W)
    val instFlushOperatorsT2 = 8.U(4.W)
    val instTransferOps2 = 9.U(4.W)
    val instPopAndTransfer = 5.U(3.W)

    val currentInst = RegInit(instWait)

    // Parsing registers
    val currentToken = RegInit(0.U(4.W))
    val accumulator = RegInit(0.U(maxValueWidth.W))
    val tempOperand = RegInit(0.U(maxValueWidth.W))

    // Default output values
    io.value.bits := 0.U
    io.value.valid := false.B

    // Main state machine
    switch(currentState) {
        is(stateIdle) {
        when(io.key_in =/= digit0) {
            when(io.key_in === opEquals) {
            // "=" is pressed with no preceding input
            io.value.valid := true.B
            io.value.bits := digit0
            }.otherwise {
            // Store the first token
            enqueueToken(io.key_in)
            currentState := stateInput
            }
        }
        }
        
        is(stateInput) {
        // Store incoming token
        enqueueToken(io.key_in)
        
        when(io.key_in === opEquals) {
            // Start parsing when equals is received
            currentState := stateParse
        }
        }
        
        is(stateParse) {
        switch(parseState) {
            is(parseIdle) {
            when(!queueEmpty) {
                // Get next token to process
                parseState := parseNextToken
                dequeueToken()
                currentToken := queueFront
            }
            }
            
            is(parseNextToken) {
            // Determine next state based on token
            parseState := parseNumber // default for digits
            
            switch(currentToken) {
                is(lParen) { parseState := parseLeftParen }
                is(opMul) { parseState := parseMult }
                is(opAdd) { parseState := parseAddSub }
                is(opSub) { parseState := parseAddSub }
                is(rParen) { parseState := parseRightParen }
                is(opEquals) { parseState := parseEquals }
            }
            }
            
            is(parseLeftParen) {
            switch(currentInst) {
                is(instWait) {
                currentInst := instStartParenGroup
                }
                is(instStartParenGroup) {
                pushOpStack(lParen)
                nestingDepth := nestingDepth + 1.U
                currentInst := instWait
                parseState := parseIdle
                }
            }
            }
            
            is(parseMult) {
            switch(currentInst) {
                is(instWait) {
                currentInst := instFinishNumber
                }
                is(instFinishNumber) {
                when(isNumberPending) {
                    // Finish current number
                    enqueuePostfix(numTerminator)
                    operandCount := operandCount + 1.U
                    isNumberPending := false.B
                    currentInst := instCheckParenDepth
                }.otherwise {
                    currentInst := instPushOperator
                }
                }
                is(instCheckParenDepth) {
                when(!depthStackEmpty && nestingDepth === depthStackTop) {
                    popDepthStack()
                    currentInst := instFlushOperatorsT
                }.otherwise {
                    currentInst := instPushOperator
                }
                }
                is(instFlushOperatorsT) {
                when(opStackTop =/= lParen) {
                    // Transfer operator to postfix
                    enqueuePostfix(opStackTop)
                    popOpStack()
                }.otherwise {
                    popOpStack() // pop '('
                    currentInst := instCheckParenDepth
                }
                }
                is(instPushOperator) {
                when(!opStackEmpty && opStackTop === opMul) {
                    // Transfer multiplication operator
                    enqueuePostfix(opStackTop)
                    popOpStack()
                }.otherwise {
                    pushOpStack(opMul)
                    operatorCount := operatorCount + 1.U
                    currentInst := instWait
                    parseState := parseIdle
                }
                }
            }
            }
            
            is(parseAddSub) {
            switch(currentInst) {
                is(instWait) {
                when(isNumberPending) {
                    currentInst := instFinishNumber
                }.elsewhen(operatorCount === operandCount) {
                    currentInst := instStartParenGroup
                }.otherwise {
                    currentInst := instPushOperator
                }
                }
                is(instFinishNumber) {
                // Finish current number
                enqueuePostfix(numTerminator)
                operandCount := operandCount + 1.U
                isNumberPending := false.B
                currentInst := instCheckParenDepth
                }
                is(instCheckParenDepth) {
                when(!depthStackEmpty && nestingDepth === depthStackTop) {
                    popDepthStack()
                    currentInst := instFlushOperatorsT
                }.otherwise {
                    when(operatorCount === operandCount) {
                    currentInst := instStartParenGroup
                    }.otherwise {
                    currentInst := instPushOperator
                    }
                }
                }
                is(instFlushOperatorsT) {
                when(opStackTop =/= lParen) {
                    // Transfer operator to postfix
                    enqueuePostfix(opStackTop)
                    popOpStack()
                }.otherwise {
                    popOpStack() // pop '('
                    currentInst := instCheckParenDepth
                }
                }
                is(instPushOperator) {
                when(!opStackEmpty && opStackTop =/= lParen) {
                    // Transfer operator to postfix
                    enqueuePostfix(opStackTop)
                    popOpStack()
                }.otherwise {
                    pushOpStack(currentToken)
                    operatorCount := operatorCount + 1.U
                    currentInst := instWait
                    parseState := parseIdle
                }
                }
                is(instStartParenGroup) {
                pushOpStack(lParen)
                pushDepthStack(nestingDepth)
                currentInst := instPushZero
                }
                is(instPushZero) {
                enqueuePostfix(digit0)
                currentInst := instPushTerminator
                }
                is(instPushTerminator) {
                enqueuePostfix(numTerminator)
                operandCount := operandCount + 1.U
                pushOpStack(currentToken)
                operatorCount := operatorCount + 1.U
                currentInst := instWait
                parseState := parseIdle
                }
            }
            }
            
            is(parseRightParen) {
            switch(currentInst) {
                is(instWait) {
                currentInst := instFinishNumber
                }
                is(instFinishNumber) {
                when(isNumberPending) {
                    // Finish current number
                    enqueuePostfix(numTerminator)
                    operandCount := operandCount + 1.U
                    isNumberPending := false.B
                    currentInst := instCheckParenDepth
                }.otherwise {
                    currentInst := instFlushOperatorsF
                }
                }
                is(instCheckParenDepth) {
                when(!depthStackEmpty && nestingDepth === depthStackTop) {
                    popDepthStack()
                    currentInst := instFlushOperatorsT
                }.otherwise {
                    currentInst := instFlushOperatorsF
                }
                }
                is(instFlushOperatorsT) {
                when(opStackTop =/= lParen) {
                    // Transfer operator to postfix
                    enqueuePostfix(opStackTop)
                    popOpStack()
                }.otherwise {
                    popOpStack() // pop '('
                    currentInst := instCheckParenDepth
                }
                }
                is(instFlushOperatorsF) {
                when(opStackTop =/= lParen) {
                    // Transfer operator to postfix
                    enqueuePostfix(opStackTop)
                    popOpStack()
                }.otherwise {
                    popOpStack() // pop '('
                    nestingDepth := nestingDepth - 1.U
                    currentInst := instCheckParenDepth2
                }
                }
                is(instCheckParenDepth2) {
                when(!depthStackEmpty && nestingDepth === depthStackTop) {
                    popDepthStack()
                    currentInst := instFlushOperatorsT2
                }.otherwise {
                    currentInst := instWait
                    parseState := parseIdle
                }
                }
                is(instFlushOperatorsT2) {
                when(opStackTop =/= lParen) {
                    // Transfer operator to postfix
                    enqueuePostfix(opStackTop)
                    popOpStack()
                }.otherwise {
                    popOpStack() // pop '('
                    currentInst := instCheckParenDepth2
                }
                }
            }
            }
            
            is(parseEquals) {
            switch(currentInst) {
                is(instWait) {
                currentInst := instFinishNumber
                }
                is(instFinishNumber) {
                when(isNumberPending) {
                    // Finish current number
                    enqueuePostfix(numTerminator)
                    operandCount := operandCount + 1.U
                    isNumberPending := false.B
                    currentInst := instCheckParenDepth
                }.otherwise {
                    currentInst := instPopAndTransfer
                }
                }
                is(instCheckParenDepth) {
                when(!depthStackEmpty && nestingDepth === depthStackTop) {
                    popDepthStack()
                    currentInst := instFlushOperatorsT
                }.otherwise {
                    currentInst := instPopAndTransfer
                }
                }
                is(instFlushOperatorsT) {
                when(opStackTop =/= lParen) {
                    // Transfer operator to postfix
                    enqueuePostfix(opStackTop)
                    popOpStack()
                }.otherwise {
                    popOpStack() // pop '('
                    currentInst := instCheckParenDepth
                }
                }
                is(instPopAndTransfer) {
                when(!opStackEmpty) {
                    enqueuePostfix(opStackTop)
                    popOpStack()
                }.otherwise {
                    // Reset counters and prepare for evaluation
                    operatorCount := 0.U
                    operandCount := 0.U
                    currentInst := instWait
                    parseState := parseIdle
                    
                    // Add end signal to postfix expression
                    enqueuePostfix(exprTerminator)
                    
                    // Reset input buffer
                    clearTokenQueue()
                    
                    // Move to evaluation state
                    currentState := stateEvaluate
                }
                }
            }
            }
            
            is(parseNumber) {
            // Add digit to postfix expression
            enqueuePostfix(currentToken)
            isNumberPending := true.B
            currentInst := instWait
            parseState := parseIdle
            }
        }
        }
        
        is(stateEvaluate) {
        switch(evalState) {
            is(evalIdle) {
            when(postfixCurrent === numTerminator) {
                // Push number to calculation stack
                pushCalcStack(accumulator)
                accumulator := 0.U
                postfixIterator := postfixIterator + 1.U
            }.elsewhen(postfixCurrent >= digit0 && postfixCurrent <= digit9) {
                // Build number
                accumulator := (accumulator << 3.U) + (accumulator << 1.U) + postfixCurrent
                postfixIterator := postfixIterator + 1.U
            }.elsewhen(postfixCurrent === exprTerminator) {
                // End of expression - output result
                currentState := stateIdle
                io.value.valid := true.B
                io.value.bits := calcStackTop
                popCalcStack()
                postfixIterator := 0.U
                clearPostfixQueue()
            }.otherwise {
                // Operator - prepare to evaluate
                evalState := evalGetRight
            }
            }
            
            is(evalGetRight) {
            // Get right operand
            accumulator := calcStackTop
            popCalcStack()
            evalState := evalGetLeft
            }
            
            is(evalGetLeft) {
            // Get left operand
            tempOperand := calcStackTop
            popCalcStack()
            evalState := evalCompute
            }
            
            is(evalCompute) {
            // Apply operator and push result
            postfixIterator := postfixIterator + 1.U
            evalState := evalIdle
            
            // Perform operation
            switch(postfixCurrent) {
                is(opAdd) { 
                pushCalcStack(tempOperand + accumulator)
                }
                is(opSub) { 
                pushCalcStack(tempOperand - accumulator)
                }
                is(opMul) { 
                pushCalcStack(tempOperand * accumulator)
                }
            }
            
            // Reset operands
            accumulator := 0.U
            tempOperand := 0.U
            }
        }
        }
    }
}