# CPack pre-build step (Windows): complete the staged install with FFmpeg and
# every MSYS2 DLL the staged programs and plugins need.
find_program(BASH_EXECUTABLE bash REQUIRED)
message(STATUS "Collecting dependencies with ${BASH_EXECUTABLE}")
execute_process(
	COMMAND "${BASH_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/collect-deps.sh" "${CPACK_TEMPORARY_DIRECTORY}"
	COMMAND_ERROR_IS_FATAL ANY
)
