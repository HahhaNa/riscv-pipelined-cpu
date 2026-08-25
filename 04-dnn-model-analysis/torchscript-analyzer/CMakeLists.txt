cmake_minimum_required(VERSION 3.0 FATAL_ERROR)
project(torchscript_analyzer)

find_package(Torch REQUIRED)

foreach(tool parameter_memory operator_shapes activation_memory flops)
  add_executable(${tool} ${tool}.cc)
  target_link_libraries(${tool} "${TORCH_LIBRARIES}")
  set_property(TARGET ${tool} PROPERTY CXX_STANDARD 17)
endforeach()
