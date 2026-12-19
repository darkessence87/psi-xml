set(SOURCES
    src/psi/xml/XmlParser.cpp
    src/psi/xml/XNode.cpp
    src/psi/xml/XTree.cpp
)

set(target_lib "psi-xml")

add_library(${target_lib} STATIC ${SOURCES})
add_library(psi::xml ALIAS ${target_lib})

target_include_directories(${target_lib}
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/psi/xml
)

psi_config_target(${target_lib})

set(TEST_SRC
    tests/XmlParserTests.cpp
    tests/XTreeTests.cpp
)
psi_make_tests("Xml" "${TEST_SRC}" "${target_lib}")

if(${PSI_BUILD_TESTS})
    # into a folder of its own: other modules put their test data next to the tests too
    add_custom_command(TARGET PSI_TEST_Xml POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_LIST_DIR}/tests/test_data ${BUILD_OUT}/xml_test_data)
endif()

psi_make_examples("1_XmlExamples" "examples/1_XmlExamples.cpp" "${target_lib}")
