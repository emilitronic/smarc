add_library(smesh_model
  src/accum_response/AccScaleUnit.cpp
  src/accum_response/AccScaleRegs.cpp
  src/accum_response/AccScaleSlotCtrl.cpp
  src/accum_response/AccScaleWorkClass.cpp
  src/accum_response/AccScaleLane.cpp
  src/accum_response/AccScaleMath.cpp
  src/accum_response/AccScalePipe.cpp
  src/accum_response/AccScaleFinite.cpp
  src/memory/Accum.cpp
  src/ArbComplete.cpp
  src/memory/ArbReadLocal.cpp
  src/memory/ArbWriteLocal.cpp
  src/dma/DmaIssueQueues.cpp
  src/dma/DmaReadCompletionMux.cpp
  src/dma/DmaReader.cpp
  src/dma/DmaWriter.cpp
  src/dma/DmaMemMux.cpp
  src/controllers/ex/ExCtrl.cpp
  src/controllers/ex/ExCtrlCompletion.cpp
  src/controllers/ex/ExCtrlDecoder.cpp
  src/controllers/ex/ExCtrlFeedSignals.cpp
  src/controllers/ex/ExCtrlMeshCntlPack.cpp
  src/controllers/ex/ExCtrlMeshCntlDeqCtrl.cpp
  src/controllers/ex/ExCtrlMeshCntlQueue.cpp
  src/controllers/ex/ExCtrlMeshInSelPad.cpp
  src/controllers/ex/ExCtrlMeshTagSelect.cpp
  src/controllers/ex/ExCtrlOperandPack.cpp
  src/controllers/ex/ExCtrlQueues.cpp
  src/controllers/ex/TransposePreloadUnroller.cpp
  src/controllers/ex/ExCtrlReadPriority.cpp
  src/controllers/ex/ExCtrlReadReqLogic.cpp
  src/controllers/ex/ExCtrlReadTag.cpp
  src/controllers/ex/ExCtrlRowFeedState.cpp
  src/controllers/ex/ExCtrlRowAddr.cpp
  src/controllers/ex/ExCtrlRowPad.cpp
  src/controllers/ex/ExCtrlState.cpp
  src/controllers/ex/ExCtrlState2.cpp
  src/controllers/ex/ExCtrlWriteback.cpp
  src/controllers/ld/LdCtrl.cpp
  src/controllers/ld/LdCtrlCmdDec.cpp
  src/controllers/ld/LdCtrlCmdTracker.cpp
  src/controllers/ld/LdCtrlDmaReq.cpp
  src/controllers/ld/LdCtrlGeom.cpp
  src/controllers/ld/LdCtrlQueues.cpp
  src/controllers/ld/LdCtrlState.cpp
  src/loop_matmul/LoopMatmul.cpp
  src/loop_matmul/LoopMatmulState.cpp
  src/loop_conv/LoopConv.cpp
  src/loop_conv/LoopConvUtilization.cpp
  src/loop_conv/LoopConvCmdQueue.cpp
  src/loop_conv/LoopConvCmdDec.cpp
  src/loop_conv/LoopConvState.cpp
  src/loop_conv/LoopConvScheduler.cpp
  src/loop_conv/LoopConvLdBias.cpp
  src/loop_conv/LoopConvLdInput.cpp
  src/loop_conv/LoopConvLdWeight.cpp
  src/loop_conv/LoopConvExecute.cpp
  src/loop_conv/LoopConvSt.cpp
  src/loop_matmul/LoopMatmulCmdQueue.cpp
  src/loop_matmul/LoopMatmulLdA.cpp
  src/loop_matmul/LoopMatmulLdB.cpp
  src/loop_matmul/LoopMatmulLdD.cpp
  src/loop_matmul/LoopMatmulUtilization.cpp
  src/loop_matmul/LoopMatmulEx.cpp
  src/loop_matmul/LoopMatmulStC.cpp
  src/loop_matmul/LoopMatmulStCSpad.cpp
  src/loop_matmul/LoopMatmulLdABArb.cpp
  src/loop_matmul/LoopMatmulCmdArb.cpp
  src/mvin/MvinLocalRouter.cpp
  src/mvin/MvinPixelRepeater.cpp
  src/mvin/ZeroWriter.cpp
  src/mvin/MvinScale.cpp
  src/mesh/MeshCore.cpp
  src/mesh/MeshHull.cpp
  src/mesh/Mesher.cpp
  src/mesh/Transposer.cpp
  src/accum_response/Normalizer.cpp
  src/accum_response/NormalizerState.cpp
  src/accum_response/NormRowChunk.cpp
  src/accum_response/NormSumLane.cpp
  src/accum_response/NormMaxLane.cpp
  src/accum_response/NormMeanDivide.cpp
  src/accum_response/NormSqrt.cpp
  src/accum_response/NormReciprocal.cpp
  src/accum_response/NormScale.cpp
  src/accum_response/NormStats.cpp
  src/SmeshCmdQueues.cpp
  src/CmdModeTagger.cpp
  src/legacy/SmeshDevice.cpp
  src/SmeshRS.cpp
  src/Smesh.cpp
  src/memory/Spad.cpp
  src/memory/SpadReadPipes.cpp
  src/memory/SpadReadRoute.cpp
  src/memory/SpadWriter.cpp
  src/controllers/st/StCtrl.cpp
  src/controllers/st/StCtrlCmdDec.cpp
  src/controllers/st/StCtrlCmdTracker.cpp
  src/controllers/st/StCtrlDmaReq.cpp
  src/controllers/st/StCtrlGeom.cpp
  src/controllers/st/StCtrlQueues.cpp
  src/controllers/st/StCtrlState.cpp
  src/mvout/StIssueCtrl.cpp
  src/mvout/StIssueMux.cpp
  src/mvout/StNormCtrl.cpp
  src/mvout/StReadCtrl.cpp
  src/mvout/StScaleCtrl.cpp
  src/mvin/WriteCtrl.cpp
)

target_include_directories(smesh_model
  PUBLIC
    include
    include/common
    include/accum_response
    include/legacy
    include/memory
    include/controllers/ex
    include/controllers/ld
    include/loop_matmul
    include/loop_conv
    include/controllers/st
    include/mesh
    include/mvin
    include/mvout
    include/dma
    ${CMAKE_CURRENT_SOURCE_DIR}/../smem/include
)

target_link_libraries(smesh_model
  PUBLIC
    cascade
)

if(BUILD_TESTING)
  get_target_property(SMESH_MODEL_SOURCES smesh_model SOURCES)
  add_library(smesh_model_dim8 ${SMESH_MODEL_SOURCES})
  target_include_directories(smesh_model_dim8 PUBLIC
    $<TARGET_PROPERTY:smesh_model,INTERFACE_INCLUDE_DIRECTORIES>)
  target_compile_definitions(smesh_model_dim8 PUBLIC SMESH_DIM=8)
  target_link_libraries(smesh_model_dim8 PUBLIC cascade)

  add_library(smesh_model_beat4 ${SMESH_MODEL_SOURCES})
  target_include_directories(smesh_model_beat4 PUBLIC
    $<TARGET_PROPERTY:smesh_model,INTERFACE_INCLUDE_DIRECTORIES>)
  target_compile_definitions(smesh_model_beat4 PUBLIC SMESH_MEM_BEAT_BYTES=4)
  target_link_libraries(smesh_model_beat4 PUBLIC cascade)

  add_library(smesh_model_mx ${SMESH_MODEL_SOURCES})
  target_sources(smesh_model_mx PRIVATE src/mx/MxCmdModeTagger.cpp src/mx/MxReadTag.cpp)
  target_include_directories(smesh_model_mx PUBLIC
    $<TARGET_PROPERTY:smesh_model,INTERFACE_INCLUDE_DIRECTORIES>
    include/mx)
  target_compile_definitions(smesh_model_mx PUBLIC SMESH_MX=1)
  target_link_libraries(smesh_model_mx PUBLIC cascade)

  add_library(smesh_model_first_layer ${SMESH_MODEL_SOURCES})
  target_include_directories(smesh_model_first_layer PUBLIC
    $<TARGET_PROPERTY:smesh_model,INTERFACE_INCLUDE_DIRECTORIES>)
  target_compile_definitions(smesh_model_first_layer PUBLIC SMESH_FIRST_LAYER_OPTIMIZATIONS=1)
  target_link_libraries(smesh_model_first_layer PUBLIC cascade)
endif()

add_executable(tb_ex_ctrl_arch
  src/tb_ex_ctrl_arch.cpp
)

target_link_libraries(tb_ex_ctrl_arch
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

add_executable(tb_rs_ld_issue
  src/tb_rs_ld_issue.cpp
)

target_link_libraries(tb_rs_ld_issue
  PRIVATE
    smesh_model
    smem_memory
    cascade
    -lz
    -ltermcap
    -lpthread
)

add_executable(tb_smesh_top_acc_full_load
  src/tb_smesh_top_acc_full_load.cpp
)

target_link_libraries(tb_smesh_top_acc_full_load
  PRIVATE
    smesh_model
    cascade
    -lz
    -ltermcap
    -lpthread
)

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
