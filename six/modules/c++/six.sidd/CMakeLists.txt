coda_add_module(
    six.sidd
    DEPS tiff-c++ six-c++)

coda_add_tests(
    MODULE_NAME six.sidd
    DIRECTORY "tests"
    DEPS cli-c++)

coda_add_tests(
    MODULE_NAME six.sidd
    DIRECTORY "unittests"
    UNITTEST)

# Install the schemas
install(DIRECTORY "conf/schema/"
        DESTINATION "conf/schema/six/")
