# The program, in four layers (see README.md). Each layer uses only the ones below it:
#   ui  ->  layout  ->  model  ->  engine
#
# Everything except the user interface goes in a library, txcore, so the tests can
# use it without opening a window.

# Warnings: treat the compiler as a reviewer.
function(tx_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

qt_add_library(txcore STATIC
    engine/tx_linebreak.c    engine/tx_linebreak.h
    engine/Units.cpp         engine/Units.h
    engine/TeXArithmetic.cpp engine/TeXArithmetic.h
    engine/Hyphenator.cpp    engine/Hyphenator.h
)
target_include_directories(txcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(txcore PUBLIC Qt6::Core)
tx_warnings(txcore)

# Files compiled into the program, read as ":/hyphen.tex" and so on.
qt_add_resources(txcore "txdata"
    PREFIX "/"
    BASE ../resources
    FILES ../resources/hyphen.tex
)

qt_add_executable(TX
    main.cpp
    ui/Application.cpp       ui/Application.h
    ui/DocumentWindow.cpp    ui/DocumentWindow.h
    ui/Menus.cpp             ui/Menus.h
    ui/PageCanvas.cpp        ui/PageCanvas.h
    platform/Platform.h
)

# The only place where the build differs by system: one implementation of
# platform/Platform.h for the Mac, one for Linux and Windows.
if(APPLE)
    target_sources(TX PRIVATE platform/Platform_mac.mm)
    target_link_libraries(TX PRIVATE "-framework AppKit")
else()
    target_sources(TX PRIVATE platform/Platform_generic.cpp)
endif()

target_link_libraries(TX PRIVATE txcore Qt6::Gui Qt6::Widgets)
target_compile_definitions(TX PRIVATE TX_VERSION="${PROJECT_VERSION}")
tx_warnings(TX)

set_target_properties(TX PROPERTIES
    MACOSX_BUNDLE TRUE                       # TX.app on the Mac
    MACOSX_BUNDLE_BUNDLE_NAME "TX"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.sashley.TX-Qt"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    WIN32_EXECUTABLE TRUE                    # a window program on Windows, no console
)
