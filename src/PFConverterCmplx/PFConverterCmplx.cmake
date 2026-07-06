set(PFCONV_NAME pfConverterCmplx)				#Plugin (shared library) target name; CMake adds .dll/.dylib/.so per platform

file(GLOB PFCONV_CPP_COMMON_SOURCES  ${CMAKE_CURRENT_LIST_DIR}/src/*.cpp)
file(GLOB PFCONV_CPP_COMMON_INCS  ${CMAKE_CURRENT_LIST_DIR}/src/*.h)
file(GLOB PFCONV_INC_GUI  ${NATID_SDK_INC}/gui/*.h)
file(GLOB PFCONV_INC_TD  ${NATID_SDK_INC}/td/*.h)
file(GLOB PFCONV_INC_CNT  ${NATID_SDK_INC}/cnt/*.h)
file(GLOB PFCONV_INC_MU  ${NATID_SDK_INC}/mu/*.h)
file(GLOB PFCONV_INC_MEM  ${NATID_SDK_INC}/mem/*.h)
file(GLOB PFCONV_INC_FO ${NATID_SDK_INC}/fo/*.h)
file(GLOB PFCONV_INC_SC ${NATID_SDK_INC}/sc/*.h)
file(GLOB PFCONV_INC_SYST ${NATID_SDK_INC}/syst/*.h)
file(GLOB PFCONV_INC_DENSE ${NATID_SDK_INC}/dense/*.h)
file(GLOB PFCONV_INC_SPARSE ${NATID_SDK_INC}/sparse/*.h)

# add shared library (plugin is a shared executatable binary file)
add_library(${PFCONV_NAME} SHARED ${PFCONV_CPP_COMMON_SOURCES} ${PFCONV_INC_GUI} ${PFCONV_CPP_COMMON_INCS}
							${PFCONV_INC_TD} ${PFCONV_INC_SYST}
							${PFCONV_INC_CNT} ${PFCONV_INC_MU} ${PFCONV_INC_MEM} ${PFCONV_INC_FO}
							${PFCONV_INC_SC} ${PFCONV_INC_DENSE} ${PFCONV_INC_SPARSE})

source_group("inc\\inc"        FILES ${PFCONV_CPP_COMMON_INCS})
source_group("inc\\gui"        FILES ${PFCONV_INC_GUI})
source_group("inc\\td"        FILES ${PFCONV_INC_TD})
source_group("inc\\cnt"        FILES ${PFCONV_INC_CNT})
source_group("inc\\dense"        FILES ${PFCONV_INC_DENSE})
source_group("inc\\mu"        FILES ${PFCONV_INC_MU})
source_group("inc\\mem"        FILES ${PFCONV_INC_MEM})
source_group("inc\\fo"        FILES ${PFCONV_INC_FO})
source_group("inc\\sc"        FILES ${PFCONV_INC_SC})
source_group("inc\\sparse"        FILES ${PFCONV_INC_SPARSE})
source_group("inc\\syst"        FILES ${PFCONV_INC_SYST})

source_group("src\\cpp"			FILES ${PFCONV_CPP_COMMON_SOURCES})

target_link_libraries(${PFCONV_NAME} debug ${MU_LIB_DEBUG} optimized ${MU_LIB_RELEASE}
										debug ${MATRIX_LIB_DEBUG} optimized ${MATRIX_LIB_RELEASE}
									  debug ${NATGUI_LIB_DEBUG} optimized ${NATGUI_LIB_RELEASE})

target_compile_definitions(${PFCONV_NAME} PUBLIC PLUGIN_EXPORTS)

setIDEPropertiesForLib(${PFCONV_NAME})
