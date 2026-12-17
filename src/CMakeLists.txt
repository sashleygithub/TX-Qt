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

    layout/Fonts.cpp         layout/Fonts.h
    layout/FontShaper.cpp    layout/FontShaper.h
    layout/GlyphProfiles.cpp layout/GlyphProfiles.h
    layout/LineBuilder.cpp   layout/LineBuilder.h
    layout/FontCatalog.cpp   layout/FontCatalog.h
    layout/LaTeXExport.cpp   layout/LaTeXExport.h
    layout/LineLength.cpp    layout/LineLength.h
    layout/MathFont.cpp      layout/MathFont.h
    layout/MathLayout.cpp    layout/MathLayout.h

    model/Types.h
    model/Json.h
    model/Math.cpp           model/Math.h
    model/Styles.cpp         model/Styles.h
    model/HeadersFooters.cpp model/HeadersFooters.h
    model/PaperSize.cpp      model/PaperSize.h
    model/DocumentSettings.cpp model/DocumentSettings.h
    model/TXFile.cpp         model/TXFile.h
    model/TeXQuotes.cpp      model/TeXQuotes.h
    model/TextEditor.cpp     model/TextEditor.h
    model/TeXCommands.cpp    model/TeXCommands.h
    model/Find.cpp           model/Find.h
    model/PlainText.cpp      model/PlainText.h
    model/Book.cpp           model/Book.h
    model/Spelling.cpp       model/Spelling.h
    layout/Typesetter.cpp    layout/Typesetter.h

    # A document and its undo history use no widgets, so they are here too, where the
    # tests can reach them.
    ui/Document.cpp          ui/Document.h
)
target_include_directories(txcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(txcore PUBLIC Qt6::Core Qt6::Gui)
tx_warnings(txcore)

# Files compiled into the program, read as ":/hyphen.tex" and so on. The license texts
# are shown in Help > About TX > Licenses; TX's own (LICENSE, at the top of the repo) is
# read as ":/licenses/GPL-3.0.txt".
set_source_files_properties(../LICENSE PROPERTIES QT_RESOURCE_ALIAS licenses/GPL-3.0.txt)
qt_add_resources(txcore "txdata"
    PREFIX "/"
    BASE ../resources
    FILES
        ../resources/hyphen.tex
        ../resources/icons/TX.png
        ../LICENSE
        ../resources/licenses/LGPL-3.0.txt
        ../resources/licenses/Qt-third-party.txt
        ../resources/fonts/GUST-FONT-LICENSE.txt
        ../resources/fonts/LPPL-1.3c.txt
        ../resources/fonts/texgyretermes-regular.otf
        ../resources/fonts/texgyretermes-bold.otf
        ../resources/fonts/texgyretermes-italic.otf
        ../resources/fonts/texgyretermes-bolditalic.otf
        ../resources/fonts/texgyrepagella-regular.otf
        ../resources/fonts/texgyrepagella-bold.otf
        ../resources/fonts/texgyrepagella-italic.otf
        ../resources/fonts/texgyrepagella-bolditalic.otf
        ../resources/fonts/texgyreheros-regular.otf
        ../resources/fonts/texgyreheros-bold.otf
        ../resources/fonts/texgyreheros-italic.otf
        ../resources/fonts/texgyreheros-bolditalic.otf
        ../resources/fonts/texgyrecursor-regular.otf
        ../resources/fonts/texgyrecursor-bold.otf
        ../resources/fonts/texgyrecursor-italic.otf
        ../resources/fonts/texgyrecursor-bolditalic.otf
        ../resources/fonts/lmroman10-regular.otf
        ../resources/fonts/lmroman10-bold.otf
        ../resources/fonts/lmroman10-italic.otf
        ../resources/fonts/lmroman10-bolditalic.otf
        ../resources/fonts/latinmodern-math.otf
        ../resources/fonts/texgyretermes-math.otf
        ../resources/fonts/texgyrepagella-math.otf
)

# Dialogs: widgets, but no window of their own, so the tests can drive them too.
qt_add_library(txdialogs STATIC
    ui/DialogParts.cpp       ui/DialogParts.h
    ui/DocumentSettingsDialog.cpp ui/DocumentSettingsDialog.h
    ui/ParagraphSettingsDialog.cpp ui/ParagraphSettingsDialog.h
    ui/CharacterSettingsDialog.cpp ui/CharacterSettingsDialog.h
    ui/PageSettingsDialog.cpp ui/PageSettingsDialog.h
    ui/HeadersFootersDialog.cpp ui/HeadersFootersDialog.h
    ui/HeadingStyleDialog.cpp ui/HeadingStyleDialog.h
    ui/FootnoteDialog.cpp    ui/FootnoteDialog.h
    ui/IndexEntryDialog.cpp  ui/IndexEntryDialog.h
    ui/HyphenationDialog.cpp ui/HyphenationDialog.h
    ui/Shortcuts.cpp         ui/Shortcuts.h
    ui/ShortcutsPanel.cpp    ui/ShortcutsPanel.h
    ui/MagnificationPopup.cpp ui/MagnificationPopup.h
    ui/LicensesDialog.cpp    ui/LicensesDialog.h
)
target_link_libraries(txdialogs PUBLIC txcore Qt6::Widgets)
tx_warnings(txdialogs)

qt_add_executable(TX
    main.cpp
    ui/Application.cpp       ui/Application.h
    ui/RecentFiles.cpp       ui/RecentFiles.h
    ui/StartWindow.cpp       ui/StartWindow.h
    ui/DocumentWindow.cpp    ui/DocumentWindow.h
    ui/Menus.cpp             ui/Menus.h
    ui/PageCanvas.cpp        ui/PageCanvas.h
    ui/PageCanvasEditing.cpp
    ui/PageCanvasMargins.cpp
    ui/PageCanvasInvisibles.cpp
    ui/PageCanvasFind.cpp
    ui/PageCanvasCommands.cpp
    ui/PageCanvasPrint.cpp
    ui/PageCanvasMath.cpp
    ui/PageCanvasTeX.cpp
    ui/PageCanvasSpelling.cpp
    ui/MathPalette.cpp       ui/MathPalette.h
    ui/FindPanel.cpp         ui/FindPanel.h
    ui/SingleInstance.cpp    ui/SingleInstance.h
    platform/Platform.h
)

# The only place where the build differs by system: one implementation of
# platform/Platform.h for the Mac, one for Linux and Windows.
if(APPLE)
    target_sources(TX PRIVATE platform/Platform_mac.mm)
    target_link_libraries(TX PRIVATE "-framework AppKit")
    # The icon goes into TX.app/Contents/Resources; Info.plist names it and the .tx type.
    set(icon ${CMAKE_CURRENT_SOURCE_DIR}/../resources/icons/TX.icns)
    target_sources(TX PRIVATE ${icon})
    set_source_files_properties(${icon} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(TX PROPERTIES
        MACOSX_BUNDLE_ICON_FILE TX.icns
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/../resources/platform/Info.plist.in)
else()
    target_sources(TX PRIVATE platform/Platform_generic.cpp)
endif()
if(WIN32)
    target_sources(TX PRIVATE ../resources/platform/TX.rc)    # the icon in TX.exe
    target_link_libraries(TX PRIVATE ole32)                    # COM, for the spell checker
endif()

target_link_libraries(TX PRIVATE txcore txdialogs Qt6::Gui Qt6::Widgets Qt6::PrintSupport Qt6::Network)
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
