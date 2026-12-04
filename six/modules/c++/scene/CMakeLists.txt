coda_add_module(
    scene
    DEPS io-c++ math.poly-c++ math.linear-c++
         polygon-c++ mem-c++ math-c++ sys-c++ str-c++
         except-c++ types-c++ config-c++ std-c++)

coda_add_tests(
    MODULE_NAME scene
    DIRECTORY "tests"
    DEPS six.sicd-c++ six.sidd-c++
    SOURCES test_scene_sicd.cpp)

coda_add_tests(
    MODULE_NAME scene
    DIRECTORY "unittests"
    DEPS six.sicd-c++
    UNITTEST)
