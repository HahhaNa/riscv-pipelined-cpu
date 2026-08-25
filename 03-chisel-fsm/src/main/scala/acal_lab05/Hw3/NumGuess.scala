package acal_lab05.Hw3

import chisel3._
import chisel3.util._

class NumGuess(seed:Int = 1) extends Module{
    require (seed > 0 , "Seed cannot be 0")

    val io  = IO(new Bundle{
        val gen = Input(Bool())
        val guess = Input(UInt(16.W))
        val puzzle = Output(Vec(4,UInt(4.W)))
        val ready  = Output(Bool())
        val g_valid  = Output(Bool())
        val A      = Output(UInt(3.W))
        val B      = Output(UInt(3.W))

        //don't care at Hw6-3-2 but should be considered at Bonus
        val s_valid = Input(Bool())
    })

    // Instantiate the PRNG
    val prng = Module(new PRNG(seed))
    prng.io.gen := io.gen
    
    io.puzzle := prng.io.puzzle
    
    val sWaitPuzzle = 0.U(4.W)
    val sWaitGuess = 1.U(4.W)
    val sInit = 2.U(4.W)
    val sCheckA0 = 3.U(4.W)
    val sCheckA1 = 4.U(4.W)
    val sCheckA2 = 5.U(4.W)
    val sCheckA3 = 6.U(4.W)
    val sCheckB0 = 7.U(4.W)
    val sCheckB1 = 8.U(4.W)
    val sCheckB2 = 9.U(4.W)
    val sCheckB3 = 10.U(4.W)
    val sResult = 11.U(4.W)
    
    val state = RegInit(sWaitPuzzle)

    // Registers to store the current guess
    val guessDigit0 = RegInit(0.U(4.W))
    val guessDigit1 = RegInit(0.U(4.W))
    val guessDigit2 = RegInit(0.U(4.W))
    val guessDigit3 = RegInit(0.U(4.W))
    
    // Registers to temporarily store the puzzle
    val puzzleDigit0 = RegInit(0.U(4.W))
    val puzzleDigit1 = RegInit(0.U(4.W))
    val puzzleDigit2 = RegInit(0.U(4.W))
    val puzzleDigit3 = RegInit(0.U(4.W))
    
    val countA = RegInit(0.U(3.W))
    val countB = RegInit(0.U(3.W))
    
    val puzzleUsed0 = RegInit(false.B)
    val puzzleUsed1 = RegInit(false.B)
    val puzzleUsed2 = RegInit(false.B)
    val puzzleUsed3 = RegInit(false.B)
    
    val guessUsed0 = RegInit(false.B)
    val guessUsed1 = RegInit(false.B)
    val guessUsed2 = RegInit(false.B)
    val guessUsed3 = RegInit(false.B)
    
    // Current guess detection
    val prevGuess = RegNext(io.guess)
    val guessChanged = io.guess =/= prevGuess
    
    // For debugging
    val debugCycle = RegInit(0.U(32.W))
    debugCycle := debugCycle + 1.U
    
    // Default output values
    io.ready := (state === sWaitGuess)
    io.g_valid := (state === sResult)
    io.A := countA
    io.B := countB
    
    // FSM
    switch(state) {
        is(sWaitPuzzle) {
            when(prng.io.ready) {
                // Store puzzle digits
                puzzleDigit0 := io.puzzle(0)
                puzzleDigit1 := io.puzzle(1)
                puzzleDigit2 := io.puzzle(2)
                puzzleDigit3 := io.puzzle(3)
                
                state := sWaitGuess
            }
        }
        
        is(sWaitGuess) {
            // When guess changes, process it
            when(guessChanged) {
                // Store the current guess
                guessDigit0 := io.guess(3, 0)    // 0's digit (rightmost)
                guessDigit1 := io.guess(7, 4)    // 1's digit
                guessDigit2 := io.guess(11, 8)   // 2's digit
                guessDigit3 := io.guess(15, 12)  // 3's digit (leftmost)
                
                state := sInit
            }
        }
        
        is(sInit) {
            // Initialize/reset all counters and flags for a new calculation
            countA := 0.U
            countB := 0.U
            
            puzzleUsed0 := false.B
            puzzleUsed1 := false.B
            puzzleUsed2 := false.B
            puzzleUsed3 := false.B
            
            guessUsed0 := false.B
            guessUsed1 := false.B
            guessUsed2 := false.B
            guessUsed3 := false.B
            
            state := sCheckA0
        }
        
        // Check for A matches one position at a time
        is(sCheckA0) {
            when(guessDigit0 === puzzleDigit0) {
                countA := countA + 1.U
                puzzleUsed0 := true.B
                guessUsed0 := true.B
            }
            state := sCheckA1
        }
        
        is(sCheckA1) {
            when(guessDigit1 === puzzleDigit1) {
                countA := countA + 1.U
                puzzleUsed1 := true.B
                guessUsed1 := true.B
            }
            state := sCheckA2
        }
        
        is(sCheckA2) {
            when(guessDigit2 === puzzleDigit2) {
                countA := countA + 1.U
                puzzleUsed2 := true.B
                guessUsed2 := true.B
            }
            state := sCheckA3
        }
        
        is(sCheckA3) {
            when(guessDigit3 === puzzleDigit3) {
                countA := countA + 1.U
                puzzleUsed3 := true.B
                guessUsed3 := true.B
            }
            state := sCheckB0
        }
        
        // Check for B matches for each guess position
        is(sCheckB0) {
            // Only check if this guess position hasn't been matched as A
            when(!guessUsed0) {
                when(!puzzleUsed1 && guessDigit0 === puzzleDigit1) {
                    countB := countB + 1.U
                    puzzleUsed1 := true.B
                    guessUsed0 := true.B
                }.elsewhen(!puzzleUsed2 && guessDigit0 === puzzleDigit2) {
                    countB := countB + 1.U
                    puzzleUsed2 := true.B
                    guessUsed0 := true.B
                }.elsewhen(!puzzleUsed3 && guessDigit0 === puzzleDigit3) {
                    countB := countB + 1.U
                    puzzleUsed3 := true.B
                    guessUsed0 := true.B
                }
            }
            
            state := sCheckB1
        }
        
        is(sCheckB1) {
            // Only check if this guess position hasn't been matched as A
            when(!guessUsed1) {
                when(!puzzleUsed0 && guessDigit1 === puzzleDigit0) {
                    countB := countB + 1.U
                    puzzleUsed0 := true.B
                    guessUsed1 := true.B
                }.elsewhen(!puzzleUsed2 && guessDigit1 === puzzleDigit2) {
                    countB := countB + 1.U
                    puzzleUsed2 := true.B
                    guessUsed1 := true.B
                }.elsewhen(!puzzleUsed3 && guessDigit1 === puzzleDigit3) {
                    countB := countB + 1.U
                    puzzleUsed3 := true.B
                    guessUsed1 := true.B
                }
            }
            
            state := sCheckB2
        }
        
        is(sCheckB2) {
            // Only check if this guess position hasn't been matched as A
            when(!guessUsed2) {
                when(!puzzleUsed0 && guessDigit2 === puzzleDigit0) {
                    countB := countB + 1.U
                    puzzleUsed0 := true.B
                    guessUsed2 := true.B
                }.elsewhen(!puzzleUsed1 && guessDigit2 === puzzleDigit1) {
                    countB := countB + 1.U
                    puzzleUsed1 := true.B
                    guessUsed2 := true.B
                }.elsewhen(!puzzleUsed3 && guessDigit2 === puzzleDigit3) {
                    countB := countB + 1.U
                    puzzleUsed3 := true.B
                    guessUsed2 := true.B
                }
            }
            
            state := sCheckB3
        }
        
        is(sCheckB3) {
            // Only check if this guess position hasn't been matched as A
            when(!guessUsed3) {
                when(!puzzleUsed0 && guessDigit3 === puzzleDigit0) {
                    countB := countB + 1.U
                    puzzleUsed0 := true.B
                    guessUsed3 := true.B
                }.elsewhen(!puzzleUsed1 && guessDigit3 === puzzleDigit1) {
                    countB := countB + 1.U
                    puzzleUsed1 := true.B
                    guessUsed3 := true.B
                }.elsewhen(!puzzleUsed2 && guessDigit3 === puzzleDigit2) {
                    countB := countB + 1.U
                    puzzleUsed2 := true.B
                    guessUsed3 := true.B
                }
            }
            
            state := sResult
        }
        
        is(sResult) {
            puzzleUsed0 := false.B
            puzzleUsed1 := false.B
            puzzleUsed2 := false.B
            puzzleUsed3 := false.B
            
            guessUsed0 := false.B
            guessUsed1 := false.B
            guessUsed2 := false.B
            guessUsed3 := false.B
            
            when(guessChanged && countA =/= 4.U) {
                state := sWaitGuess
            }
        }
    }
}