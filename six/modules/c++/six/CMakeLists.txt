coda_add_module(
    six
    DEPS XML_DATA_CONTENT-static-c nitf-c++
         scene-c++ logging-c++ xml.lite-c++ mem-c++ sys-c++ str-c++
         except-c++ types-c++ config-c++ std-c++
         ${CMAKE_DL_LIBS})


set(DEFAULT_SCHEMA_PATH "${CMAKE_INSTALL_PREFIX}/conf/schema/six")
target_compile_definitions(six-c++ PRIVATE
                           DEFAULT_SCHEMA_PATH="${DEFAULT_SCHEMA_PATH}")

coda_add_tests(
    MODULE_NAME six
    DIRECTORY "tests")

coda_add_tests(
    MODULE_NAME six
    DIRECTORY "unittests"
    UNITTEST)

if(CODA_BUILD_TESTS)
    target_compile_definitions(six_test_xml_control PRIVATE
                               DEFAULT_SCHEMA_PATH="${DEFAULT_SCHEMA_PATH}")
endif()
