set(TESTPFCONV_NAME testPFConverterCmplx)

file(GLOB TESTPFCONV_SOURCES  ${CMAKE_CURRENT_LIST_DIR}/src/*.cpp)
file(GLOB TESTPFCONV_INCS  ${CMAKE_CURRENT_LIST_DIR}/src/*.h)
set(TESTPFCONV_PLIST  ${CMAKE_CURRENT_LIST_DIR}/src/Info.plist)
file(GLOB TESTPFCONV_INC_TD  ${NATID_SDK_INC}/td/*.h)
file(GLOB TESTPFCONV_INC_GUI ${NATID_SDK_INC}/gui/*.h)
file(GLOB TESTPFCONV_INC_SYST ${NATID_SDK_INC}/syst/*.h)
file(GLOB TESTPFCONV_INC_SC ${NATID_SDK_INC}/sc/*.h)
file(GLOB TESTPFCONV_INC_FO ${NATID_SDK_INC}/fo/*.h)
file(GLOB TESTPFCONV_INC_ARCH ${NATID_SDK_INC}/arch/*.h)

# add executable
add_executable(${TESTPFCONV_NAME} ${TESTPFCONV_INCS} ${TESTPFCONV_SOURCES} ${TESTPFCONV_INC_TD}
			${TESTPFCONV_INC_GUI} ${TESTPFCONV_INC_SYST} ${TESTPFCONV_INC_SC} ${TESTPFCONV_INC_FO} ${TESTPFCONV_INC_ARCH} )

source_group("inc"            FILES ${TESTPFCONV_INCS})
source_group("inc\\td"        FILES ${TESTPFCONV_INC_TD})
source_group("inc\\gui"        FILES ${TESTPFCONV_INC_GUI})
source_group("inc\\arch"        FILES ${TESTPFCONV_INC_ARCH})
source_group("inc\\fo"        FILES ${TESTPFCONV_INC_FO})
source_group("inc\\sc"        FILES ${TESTPFCONV_INC_SC})
source_group("inc\\syst"        FILES ${TESTPFCONV_INC_SYST})

source_group("src"            FILES ${TESTPFCONV_SOURCES})

target_link_libraries(${TESTPFCONV_NAME} debug ${MU_LIB_DEBUG} debug ${NATGUI_LIB_DEBUG}
										optimized ${MU_LIB_RELEASE} optimized ${NATGUI_LIB_RELEASE})

set(PLUGIN_DIR_LOG "$<$<CONFIG:Release>:${CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE}>$<$<CONFIG:Debug>:${CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG}>")

# Pass it as a macro definition to the application code
target_compile_definitions(${TESTPFCONV_NAME} PRIVATE
    PLUGIN_DIR="${PLUGIN_DIR_LOG}"
)

setTargetPropertiesForGUIApp(${TESTPFCONV_NAME} ${TESTPFCONV_PLIST})

setIDEPropertiesForGUIExecutable(${TESTPFCONV_NAME} ${CMAKE_CURRENT_LIST_DIR})

setPlatformDLLPath(${TESTPFCONV_NAME})
