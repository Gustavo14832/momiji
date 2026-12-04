# Apply the same ID type in the pinned library and every C++ consumer.
# SessionId {-1, 0} without a fixed underlying type cannot represent the
# positive IDs that AAudioStream_getSessionId returns after allocation.
set(oboe_definitions "${CMAKE_CURRENT_LIST_DIR}/src/main/cpp/oboe/include/oboe/Definitions.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${oboe_definitions}")
file(READ "${oboe_definitions}" oboe_definitions_text)
string(REPLACE "enum SessionId {" "enum SessionId : int32_t {" oboe_definitions_text "${oboe_definitions_text}")
set(oboe_overlay "${CMAKE_CURRENT_BINARY_DIR}/oboe-include")
file(GENERATE OUTPUT "${oboe_overlay}/oboe/Definitions.h" CONTENT "${oboe_definitions_text}")

add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/src/main/cpp/oboe" "${CMAKE_CURRENT_BINARY_DIR}/oboe")
target_include_directories(oboe BEFORE PUBLIC "${oboe_overlay}")
# The pinned resampler relies on a transitive declaration of assert.
target_compile_options(oboe PRIVATE -include cassert)
