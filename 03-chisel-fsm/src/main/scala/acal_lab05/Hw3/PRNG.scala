package acal_lab05.Hw3

import chisel3._
import chisel3.util._

class PRNG(seed:Int) extends Module{
    val io = IO(new Bundle{
        val gen = Input(Bool())
        val puzzle = Output(Vec(4,UInt(4.W)))
        val ready = Output(Bool())
    })

    val initialValue = "b1000_0111_0011_0101".U(16.W)
    val lfsr = RegInit(initialValue)
    
    // LFSR shift: with [15]^[13]^[12]^[10]
    def shiftLFSR(in: UInt): UInt = {
        val newBit = in(15) ^ in(13) ^ in(12) ^ in(10)
        Cat(in(14, 0), newBit)
    }
    
    // Shift LFSR
    lfsr := shiftLFSR(lfsr)
    
    // State defs
    val sIdle :: sGenDigit1 :: sGenDigit2 :: sGenDigit3 :: sGenDigit4 :: sCheckUnique :: sReady :: Nil = Enum(7)
    val state = RegInit(sIdle)
    
    // Puzzle storage
    val digits = RegInit(VecInit(Seq.fill(4)(0.U(4.W))))
    val tempDigits = RegInit(VecInit(Seq.fill(4)(0.U(4.W))))
    
    // History of previous puzzles
    val prevPuzzles = RegInit(VecInit(Seq.fill(100)(VecInit(Seq.fill(4)(0.U(4.W))))))
    val puzzleCount = RegInit(0.U(7.W))
    
    // Control registers
    val attempts = RegInit(0.U(5.W))
    val maxAttempts = 20.U
    val usedDigits = RegInit(0.U(10.W))
    val isUnique = RegInit(true.B)
    val checkIndex = RegInit(0.U(7.W))
    
    val genReg = RegNext(io.gen)
    val genPulse = io.gen && !genReg
    
    // Output
    io.puzzle := digits
    io.ready := state === sReady
    
    // FSM
    switch(state) {
        is(sIdle) {
            when(genPulse) {
                usedDigits := 0.U
                attempts := 0.U
                isUnique := true.B
                checkIndex := 0.U
                state := sGenDigit1
            }
        }
        
        is(sGenDigit1) {
            // Generate 1st digit
            val digit = lfsr(3, 0) % 10.U // map 10-15 to 0-5
            
            tempDigits(0) := digit
            usedDigits := 1.U << digit
            state := sGenDigit2
        }
        
        is(sGenDigit2) {
            // Generate 2nd digit
            val digit = lfsr(7, 4) % 10.U
            
            when((usedDigits & (1.U << digit)) === 0.U) {
                tempDigits(1) := digit
                usedDigits := usedDigits | (1.U << digit)
                state := sGenDigit3
            }
            // If duplicate exists, continuse LFSR
        }
        
        is(sGenDigit3) {
            val digit = lfsr(11, 8) % 10.U
            
            when((usedDigits & (1.U << digit)) === 0.U) {
                tempDigits(2) := digit
                usedDigits := usedDigits | (1.U << digit)
                state := sGenDigit4
            }
            // If duplicate exists, continuse LFSR
        }
        
        is(sGenDigit4) {
            val digit = lfsr(15, 12) % 10.U
            
            when((usedDigits & (1.U << digit)) === 0.U) {
                tempDigits(3) := digit
                usedDigits := usedDigits | (1.U << digit)
                isUnique := true.B
                checkIndex := 0.U
                state := sCheckUnique
            }
        }
        
        is(sCheckUnique) {
            // Check puzzle exists in history or not
            when(checkIndex < puzzleCount) {
                val matches = tempDigits(0) === prevPuzzles(checkIndex)(0) && 
                            tempDigits(1) === prevPuzzles(checkIndex)(1) && 
                            tempDigits(2) === prevPuzzles(checkIndex)(2) && 
                            tempDigits(3) === prevPuzzles(checkIndex)(3)
                
                when(matches) {
                    isUnique := false.B
                }
                
                checkIndex := checkIndex + 1.U
            }.otherwise {
                // Finished checking history
                when(isUnique || attempts >= maxAttempts) {
                    digits := tempDigits
                    
                    // Add to history
                    when(puzzleCount < 100.U) {
                        prevPuzzles(puzzleCount) := tempDigits
                        puzzleCount := puzzleCount + 1.U
                    }.otherwise {
                        // Shift history if full
                        for (i <- 0 until 99) {
                        prevPuzzles(i) := prevPuzzles(i + 1)
                        }
                        prevPuzzles(99) := tempDigits
                    }
                    
                    state := sReady
                }.otherwise {
                    // Not unique, try again
                    usedDigits := 0.U
                    attempts := attempts + 1.U
                    state := sGenDigit1
                }
            }
        }
        
        is(sReady) {
            when(genPulse) {
                // Reset for next
                usedDigits := 0.U
                attempts := 0.U
                isUnique := true.B
                checkIndex := 0.U
                state := sGenDigit1
            }
        }
    }
}