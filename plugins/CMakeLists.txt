# Python plugins and their shared library. New folders are picked up without changes here.
set(LULLABY_PLUGIN_FILTER
    PATTERN "tests" EXCLUDE
    PATTERN "test_*.py" EXCLUDE
    PATTERN "conftest.py" EXCLUDE
    PATTERN "__pycache__" EXCLUDE
    PATTERN ".pytest_cache" EXCLUDE
    PATTERN "CMakeLists.txt" EXCLUDE
    PATTERN "README.md" EXCLUDE
)
file(COPY ./ DESTINATION ${SYNFIG_BUILD_ROOT}/share/synfig/plugins ${LULLABY_PLUGIN_FILTER})
# USE_SOURCE_PERMISSIONS: the bundled Rhubarb stays executable
install(DIRECTORY ./ DESTINATION share/synfig/plugins USE_SOURCE_PERMISSIONS ${LULLABY_PLUGIN_FILTER})
