package acal_lab05.Hw2

import chisel3._
import chisel3.util._

class NegIntGen extends Module{
    val io = IO(new Bundle{
        val key_in = Input(UInt(4.W))
        val value = Output(Valid(UInt(32.W)))
    })

    //please implement your code below
    io.value.valid := false.B
    io.value.bits := 0.U

    val equal = WireDefault(false.B)
    equal := io.key_in === 15.U

    val sIdle :: sAccept :: sEqual :: sSign :: Nil = Enum(4)
    val state = RegInit(sIdle)


    //Next State Decoder
    switch(state){
        is(sIdle){
            state := sAccept
        }
        is(sAccept){
            when(io.key_in === 11.U) {state := sSign} // === '-'
            .elsewhen(equal) {state := sEqual}
        }
        is(sSign) {
            when(equal) {state := sEqual}
        }
        is(sEqual){
            state := sAccept
        }
    }

    val in_buffer = RegNext(io.key_in)

    val number = RegInit(0.U(32.W))
    when(state === sAccept){
        number := (number<<3.U) + (number<<1.U) + in_buffer
    }.elsewhen(state === sSign){
        when(in_buffer === 14.U) {
            number := (~number) + 1.U
        }. elsewhen(in_buffer === 11.U) { // between 0~9
            number := 0.U
        }. elsewhen(in_buffer >= 0.U && in_buffer <= 9.U) { // between 0~9
            number := (number<<3.U) + (number<<1.U) + in_buffer
        }
    }.elsewhen(state === sEqual){
        in_buffer := 0.U
        number := 0.U
    }

    // when(state === sSign || state === sAccept) {
    //     printf("State: %d, Input: %d, Number: %d, isNegative: %b\n", 
    //             state, io.key_in, number, io.key_in===11.U)
    // }
    


    io.value.valid := Mux(state === sEqual,true.B,false.B)
    io.value.bits := number
}
