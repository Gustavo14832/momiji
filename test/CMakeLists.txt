
add_library(munit "${CMAKE_CURRENT_SOURCE_DIR}/munit/munit.c")
target_include_directories(munit PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/munit")

add_executable(chiaki-unit
		main.c
		http.c
		rpcrypt.c
		gkcrypt.c
		takion.c
		seqnum.c
		keystate.c
		reorderqueue.c
		fec.c
		frameprocessor.c
		test_log.c
		test_log.h
		bitstream.c
		regist.c)

target_link_libraries(chiaki-unit chiaki-lib munit)

add_test(unit chiaki-unit)

if(CHIAKI_ENABLE_RUDP)
    # Exercise the private PSN notification queue without opening a network connection.
    add_executable(psn-notifications psn-notifications.c)
    target_include_directories(psn-notifications PRIVATE $<TARGET_PROPERTY:chiaki-lib,INCLUDE_DIRECTORIES>)
    target_link_libraries(psn-notifications chiaki-lib munit)
    add_test(NAME psn-notifications COMMAND psn-notifications)
endif()
