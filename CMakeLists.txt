cmake_minimum_required(VERSION 3.21)
project(SimhiOffice VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets PrintSupport Sql)
find_package(ZLIB REQUIRED)

add_library(simhi_core Core/FileIO.cpp Core/Csv.cpp Core/Zip.cpp Core/I18n.cpp)
target_include_directories(simhi_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(simhi_core PUBLIC Qt6::Core ZLIB::ZLIB)

add_library(simhi_word Shared/EditorWindow.cpp SimhiWord/WordWindow.cpp SimhiWord/WordFeatures.cpp SimhiWord/WordDocument.cpp SimhiWord/WordTools.cpp SimhiWord/WordDocx.cpp SimhiWord/WordAutoSave.cpp SimhiWord/WordSpellCheck.cpp SimhiWord/WordRuler.cpp SimhiWord/WordIcons.cpp SimhiWord/WordRibbon.cpp SimhiWord/WordPageEdit.cpp SimhiWord/WordTitleBar.cpp SimhiWord/WordImage.cpp)
target_link_libraries(simhi_word PUBLIC simhi_core Qt6::Widgets Qt6::PrintSupport Qt6::Sql)

add_library(simhi_excel
    SimhiExcel/ExcelFormula.cpp
    SimhiExcel/ExcelWorkbook.cpp
    SimhiExcel/ExcelFormats.cpp
    SimhiExcel/ExcelIcons.cpp
    SimhiExcel/ExcelModel.cpp
    SimhiExcel/SheetWindow.cpp
    SimhiExcel/SheetFeatures.cpp)
target_link_libraries(simhi_excel PUBLIC simhi_word)

add_library(simhi_ppt
    SimhiPowerPoint/PptIcons.cpp
    SimhiPowerPoint/PptDocument.cpp
    SimhiPowerPoint/SlideCanvas.cpp
    SimhiPowerPoint/SlideShowDialog.cpp
    SimhiPowerPoint/SlideWindow.cpp)
target_link_libraries(simhi_ppt PUBLIC simhi_word)

add_executable(simhi-office
    OfficeHub/main.cpp OfficeHub/Hub.cpp OfficeHub/SettingsWidget.cpp)
target_link_libraries(simhi-office PRIVATE simhi_excel simhi_ppt)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
    add_executable(simhi-core-tests Tests/CoreTests.cpp)
    target_link_libraries(simhi-core-tests PRIVATE simhi_core Qt6::Test)
    add_test(NAME core COMMAND simhi-core-tests)
    add_executable(simhi-word-tests Tests/WordTests.cpp)
    target_link_libraries(simhi-word-tests PRIVATE simhi_word Qt6::Test)
    add_test(NAME word COMMAND simhi-word-tests)
    set_tests_properties(word PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(simhi-excel-tests Tests/ExcelTests.cpp)
    target_link_libraries(simhi-excel-tests PRIVATE simhi_excel Qt6::Test)
    add_test(NAME excel COMMAND simhi-excel-tests)
    set_tests_properties(excel PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(simhi-ppt-tests Tests/PptTests.cpp)
    target_link_libraries(simhi-ppt-tests PRIVATE simhi_ppt Qt6::Test)
    add_test(NAME ppt COMMAND simhi-ppt-tests)
    set_tests_properties(ppt PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

include(GNUInstallDirs)
install(TARGETS simhi-office RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES Resources/simhi-office.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES Resources/simhi-office.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
set(CPACK_PACKAGE_NAME "simhi-office")
set(CPACK_PACKAGE_CONTACT "Hyggshi OS Research Technology")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Offline-first desktop office suite")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_GENERATOR "DEB")
include(CPack)
