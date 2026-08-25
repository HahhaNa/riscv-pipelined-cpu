package acal_lab05.Hw1

import chisel3._
import chisel3.util._
import acal_lab05.Lab1._

class TrafficLight_p(Ytime:Int, Gtime:Int, Ptime:Int) extends Module{
  val io = IO(new Bundle{
    val P_button = Input(Bool())
    val H_traffic = Output(UInt(2.W))
    val V_traffic = Output(UInt(2.W))
    val P_traffic = Output(UInt(2.W))
    val timer     = Output(UInt(5.W))
  })

  //please implement your code below...
  io.H_traffic := 0.U
  io.V_traffic := 0.U
  io.P_traffic := 0.U
  io.timer := 0.U


  //parameter declaration
  val Off = 0.U
  val Red = 1.U
  val Yellow = 2.U
  val Green = 3.U

  val sIdle :: sHGVR :: sHYVR :: sHRVG :: sHRVY :: sPG :: Nil = Enum(6)

  //State register
  val state = RegInit(sIdle)

  //Counter============================
  val cntMode = WireDefault(0.U(2.W))
  val cntReg = RegInit(0.U(4.W))
  val cntDone = Wire(Bool())
  cntDone := cntReg === 0.U

  // Store the state where the pedestrian button was pressed
  val returnState = RegInit(sIdle)

  when(cntDone){
    when(cntMode === 0.U){
      cntReg := (Gtime-1).U
    }.elsewhen(cntMode === 1.U){
      cntReg := (Ytime-1).U
    }.elsewhen(cntMode === 2.U){
      cntReg := (Ptime-1).U
    }
  }
  .elsewhen(io.P_button === true.B) {
    cntReg := (Ptime-1).U
  }
  .otherwise{
    cntReg := cntReg - 1.U
  }
  //Counter end========================


  //Next State Decoder

  switch(state){
    is(sIdle){
      state := sHGVR
    } 
    is(sHGVR){
      when(cntDone) {state := sHYVR}
      .elsewhen(io.P_button === true.B && cntDone === false.B) {
        returnState := sHGVR
        state := sPG
      }
    }
    is(sHYVR){
      when(cntDone) {state := sHRVG}
      .elsewhen(io.P_button === true.B && cntDone === false.B) {
        returnState := sHYVR
        state := sPG
      }
    }
    is(sHRVG){
      when(cntDone) {state := sHRVY}
      .elsewhen(io.P_button === true.B && cntDone === false.B) {
        returnState := sHRVG
        state := sPG
      }
    }
    is(sHRVY){
      when(cntDone) {
        state := sPG
        returnState := sHGVR
      }
      .elsewhen(io.P_button === true.B && cntDone === false.B) {
        returnState := sHRVY
        state := sPG
      }
    }
    is(sPG) {
      when(cntDone) {state := returnState}
    }
  }
  

  //Output Decoder
  //Default statement
  cntMode := 0.U
  io.H_traffic := Off
  io.V_traffic := Off

  switch(state){
    is(sHGVR){
      cntMode := 1.U
      io.H_traffic := Green
      io.V_traffic := Red
      io.P_traffic := Red
    }
    is(sHYVR){
      cntMode := 0.U
      io.H_traffic := Yellow
      io.V_traffic := Red
      io.P_traffic := Red
    }
    is(sHRVG){
      cntMode := 1.U
      io.H_traffic := Red
      io.V_traffic := Green
      io.P_traffic := Red
    }
    is(sHRVY){
      cntMode := 2.U
      io.H_traffic := Red
      io.V_traffic := Yellow
      io.P_traffic := Red
    }
    is(sPG) {

      when(returnState === sHYVR || returnState === sHRVY) {
        cntMode := 1.U
      } .otherwise {
        cntMode := 0.U
      }
      
      io.H_traffic := Red
      io.V_traffic := Red
      io.P_traffic := Green
    }
  }

  io.timer := cntReg
}