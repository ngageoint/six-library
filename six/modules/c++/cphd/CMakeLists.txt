set(MODULE_NAME cphd)

coda_add_module(
    cphd
    DEPS mt-c++ six.sicd-c++)

coda_add_tests(
    MODULE_NAME ${MODULE_NAME}
    DIRECTORY "tests"
    DEPS cli-c++)

coda_add_tests(
    MODULE_NAME ${MODULE_NAME}
    DIRECTORY "unittests"
    UNITTEST)

# Install the schemas
file(GLOB cphd_schemas "${CMAKE_CURRENT_SOURCE_DIR}/conf/schema/*")
install(FILES ${cphd_schemas} DESTINATION "conf/schema/six")
