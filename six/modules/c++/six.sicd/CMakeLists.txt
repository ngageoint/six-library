coda_add_module(
    six.sicd
    DEPS six-c++ sys-c++ str-c++ units-c++
        except-c++ types-c++ config-c++ std-c++)

coda_add_tests(
    MODULE_NAME six.sicd
    DIRECTORY "tests"
    DEPS cli-c++)

coda_add_tests(
    MODULE_NAME six.sicd
    DIRECTORY "unittests"
    UNITTEST)

# Install the schemas
install(DIRECTORY "conf/schema/"
        DESTINATION "conf/schema/six/")

if (Python_Development_FOUND)
    # Install the Python schemas
    install(DIRECTORY "conf/schema/"
            DESTINATION "${CODA_PYTHON_SITE_PACKAGES}/pysix/schema/")
endif()
