cmake_minimum_required(VERSION 3.20)

# Work only on copies and never start the game.
string(RANDOM LENGTH 12 run_id)
set(work "${CMAKE_CURRENT_BINARY_DIR}/WoH test ${run_id}")
file(MAKE_DIRECTORY "${work}")
configure_file("${LAUNCHER}" "${work}/WoH.exe" COPYONLY)

function(check_bundle expected)
    execute_process(COMMAND "${work}/WoH.exe" --check-bundle
        RESULT_VARIABLE result TIMEOUT 15)
    if(NOT "${result}" STREQUAL "${expected}")
        message(FATAL_ERROR "WoH --check-bundle returned ${result}, expected ${expected}")
    endif()
endfunction()

check_bundle(1) # missing dependencies
configure_file("${PATCH}" "${work}/WoH_data.dll" COPYONLY)
check_bundle(1) # missing Steam app ID
configure_file("${APPID}" "${work}/steam_appid.txt" COPYONLY)
file(READ "${work}/steam_appid.txt" id)
string(STRIP "${id}" id)
if(NOT id STREQUAL "2052410")
    message(FATAL_ERROR "Incorrect Steam app ID")
endif()
check_bundle(0)
if(EXISTS "${work}/WoH.runtime.exe")
    message(FATAL_ERROR "Temporary game was left behind")
endif()

file(WRITE "${work}/WoH.runtime.exe" "occupied")
check_bundle(1)
file(READ "${work}/WoH.runtime.exe" sentinel)
if(NOT sentinel STREQUAL "occupied")
    message(FATAL_ERROR "Launcher overwrote an existing file")
endif()
file(REMOVE "${work}/WoH.runtime.exe" "${work}/WoH.exe"
            "${work}/WoH_data.dll" "${work}/steam_appid.txt")
