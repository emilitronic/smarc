add_executable(tb_loop_matmul_config tb_loop_matmul_config.cpp)
add_executable(tb_loop_matmul_ld_a tb_loop_matmul_ld_a.cpp)
add_executable(tb_loop_matmul_ld_b tb_loop_matmul_ld_b.cpp)
add_executable(tb_loop_matmul_ld_d tb_loop_matmul_ld_d.cpp)
add_executable(tb_loop_matmul_utilization
  tb_loop_matmul_utilization.cpp
)
target_link_libraries(tb_loop_matmul_utilization PRIVATE smesh_model cascade -lz -ltermcap -lpthread)
set_target_properties(tb_loop_matmul_utilization PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
add_test(NAME smesh_unit_loop_matmul_utilization COMMAND tb_loop_matmul_utilization)
set_tests_properties(smesh_unit_loop_matmul_utilization PROPERTIES
  LABELS "unit;loop_matmul"
  TIMEOUT 10
)
add_executable(tb_loop_matmul_ex tb_loop_matmul_ex.cpp)
add_executable(tb_loop_matmul_st_c tb_loop_matmul_st_c.cpp)
add_executable(tb_loop_matmul_st_c_spad tb_loop_matmul_st_c_spad.cpp)
add_executable(tb_loop_matmul_ld_ab_arb tb_loop_matmul_ld_ab_arb.cpp)
add_executable(tb_loop_matmul_cmd_arb tb_loop_matmul_cmd_arb.cpp)
add_executable(tb_loop_matmul_stream tb_loop_matmul_stream.cpp)
add_executable(tb_loop_matmul_reuse tb_loop_matmul_reuse.cpp)
add_executable(tb_loop_matmul_ld_blocked tb_loop_matmul_ld_blocked.cpp)
target_link_libraries(tb_loop_matmul_ld_blocked PRIVATE smesh_model cascade -lz -ltermcap -lpthread)
set_target_properties(tb_loop_matmul_ld_blocked PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
foreach(placement shared separate cross_a cross_b reuse)
  add_test(NAME smesh_unit_loop_matmul_ld_blocked_${placement}
           COMMAND tb_loop_matmul_ld_blocked -test=${placement})
  set_tests_properties(smesh_unit_loop_matmul_ld_blocked_${placement} PROPERTIES
    LABELS "unit;loop_matmul" TIMEOUT 10)
endforeach()
add_executable(tb_loop_matmul_st_blocked tb_loop_matmul_st_blocked.cpp)
target_link_libraries(tb_loop_matmul_st_blocked PRIVATE smesh_model cascade -lz -ltermcap -lpthread)
set_target_properties(tb_loop_matmul_st_blocked PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
foreach(destination dram spad)
  if(destination STREQUAL "spad")
    set(to_spad true)
  else()
    set(to_spad false)
  endif()
  foreach(skip_ex true false)
    add_test(NAME smesh_unit_loop_matmul_st_blocked_${destination}_${skip_ex}
             COMMAND tb_loop_matmul_st_blocked -to_spad=${to_spad} -skip_ex=${skip_ex})
    set_tests_properties(smesh_unit_loop_matmul_st_blocked_${destination}_${skip_ex} PROPERTIES
      LABELS "unit;loop_matmul" TIMEOUT 10)
  endforeach()
endforeach()

target_link_libraries(tb_loop_matmul_config
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

target_link_libraries(tb_loop_matmul_ld_a
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

target_link_libraries(tb_loop_matmul_ld_b
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

target_link_libraries(tb_loop_matmul_ld_d
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

target_link_libraries(tb_loop_matmul_ex
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

target_link_libraries(tb_loop_matmul_st_c
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

target_link_libraries(tb_loop_matmul_st_c_spad
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

target_link_libraries(tb_loop_matmul_ld_ab_arb
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

target_link_libraries(tb_loop_matmul_cmd_arb
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

target_link_libraries(tb_loop_matmul_stream
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

target_link_libraries(tb_loop_matmul_reuse
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

set_target_properties(tb_loop_matmul_config PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
set_target_properties(tb_loop_matmul_ld_a PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
set_target_properties(tb_loop_matmul_ld_b PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
set_target_properties(tb_loop_matmul_ld_d PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
set_target_properties(tb_loop_matmul_ex PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
set_target_properties(tb_loop_matmul_st_c PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
set_target_properties(tb_loop_matmul_st_c_spad PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
set_target_properties(tb_loop_matmul_ld_ab_arb PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
set_target_properties(tb_loop_matmul_cmd_arb PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
set_target_properties(tb_loop_matmul_stream PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)
set_target_properties(tb_loop_matmul_reuse PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smesh"
)

add_test(NAME smesh_unit_loop_matmul_config COMMAND tb_loop_matmul_config)
add_test(NAME smesh_unit_loop_matmul_ld_a COMMAND tb_loop_matmul_ld_a)
add_test(NAME smesh_unit_loop_matmul_ld_b COMMAND tb_loop_matmul_ld_b)
add_test(NAME smesh_unit_loop_matmul_ld_d COMMAND tb_loop_matmul_ld_d)
add_test(NAME smesh_unit_loop_matmul_ex COMMAND tb_loop_matmul_ex)
add_test(NAME smesh_unit_loop_matmul_st_c COMMAND tb_loop_matmul_st_c)
add_test(NAME smesh_unit_loop_matmul_st_c_spad COMMAND tb_loop_matmul_st_c_spad)
add_test(NAME smesh_unit_loop_matmul_ld_ab_arb COMMAND tb_loop_matmul_ld_ab_arb)
add_test(NAME smesh_unit_loop_matmul_cmd_arb COMMAND tb_loop_matmul_cmd_arb)
add_test(NAME smesh_unit_loop_matmul_stream COMMAND tb_loop_matmul_stream)
add_test(NAME smesh_unit_loop_matmul_reuse COMMAND tb_loop_matmul_reuse)
set_tests_properties(smesh_unit_loop_matmul_config smesh_unit_loop_matmul_ld_a smesh_unit_loop_matmul_ld_b smesh_unit_loop_matmul_ld_d smesh_unit_loop_matmul_ex smesh_unit_loop_matmul_st_c smesh_unit_loop_matmul_st_c_spad smesh_unit_loop_matmul_ld_ab_arb smesh_unit_loop_matmul_cmd_arb smesh_unit_loop_matmul_stream smesh_unit_loop_matmul_reuse PROPERTIES
  LABELS "unit;loop_matmul"
  TIMEOUT 10
)
