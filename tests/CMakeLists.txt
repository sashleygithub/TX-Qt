# Unit tests, ported from SelfTest.swift. Run them all with `ctest --test-dir build`
# (or the Testing view in VS Code).

function(tx_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE txcore Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    # No screen needed: Qt draws into memory ("offscreen"), so the tests run in CI too.
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

tx_test(test_engine)
tx_test(test_fonts)
tx_test(test_linebuilder)
tx_test(test_model)
tx_test(test_document)
tx_test(test_editing)
tx_test(test_math)

# Dialogs need widgets.
tx_test(test_dialogs)
target_link_libraries(test_dialogs PRIVATE txdialogs)
