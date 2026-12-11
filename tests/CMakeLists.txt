# Unit tests, ported from SelfTest.swift. Run them all with `ctest --test-dir build`
# (or the Testing view in VS Code).

function(tx_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE txcore Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

tx_test(test_engine)
