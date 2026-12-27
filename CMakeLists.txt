cmake_minimum_required(VERSION 3.20)

project(WingGifEditor2 LANGUAGES CXX)

set(WINGGIF_PACKAGE_VERSION "2.0.0")
set(PROJECT_VERSION "${WINGGIF_PACKAGE_VERSION}")
string(REGEX MATCH "^[0-9]+\\.[0-9]+\\.[0-9]+" WINGGIF_NUMERIC_VERSION
             "${PROJECT_VERSION}")

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)

find_package(Qt6 6.10 REQUIRED COMPONENTS Widgets Concurrent LinguistTools Svg Xml)

option(WINGGIF_USE_FRAMELESS "Use borderless windows to ensure UI uniformity"
       ON)
option(WINGGIF_OPTIMIZE_FOR_NATIVE
       "Build with native optimization (less portable)" OFF)
if(WINGGIF_USE_FRAMELESS)
    set(QT_CREATOR_SKIP_MAINTENANCE_TOOL_PROVIDER ON)
    set(QT_NO_PRIVATE_MODULE_WARNING ON)
    find_package(Qt6 REQUIRED GuiPrivate CorePrivate WidgetsPrivate)
endif()

add_definitions(-DWINGGIF_VERSION="${PROJECT_VERSION}"
                -DAPP_ORG="WingCloudStudio" -DAPP_NAME="${PROJECT_NAME}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/WINGGIF_VERSION" ${PROJECT_VERSION})
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/QT_VERSION" ${QT_VERSION_MAJOR})

add_subdirectory(3rdparty/giflib)

if(MSVC)
    string(APPEND CMAKE_CXX_FLAGS " /utf-8")
    string(APPEND CMAKE_C_FLAGS " /utf-8")
endif()

if(WINGGIF_USE_FRAMELESS)
    option(QWINDOWKIT_BUILD_STATIC "Build static libraries" TRUE)
    option(QWINDOWKIT_INSTALL "Install library" OFF)
    add_subdirectory(3rdparty/qwindowkit)
    add_definitions(-DWINGHEX_USE_FRAMELESS)

    set(WIDGET_FRAME_SRC
        src/widgetframe/windowbar.cpp
        src/widgetframe/windowbar.h
        src/widgetframe/windowbar_p.h
        src/widgetframe/windowbutton.cpp
        src/widgetframe/windowbutton.h
        src/widgetframe/windowbutton_p.h
        src/class/framelesshelper.h
        src/class/framelesshelper.cpp)
else()
    set(WIDGET_FRAME_SRC)
endif()

if(WINGGIF_OPTIMIZE_FOR_NATIVE)
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("-march=native" COMPILER_SUPPORTS_MARCH_NATIVE)
    if(COMPILER_SUPPORTS_MARCH_NATIVE)
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -march=native")
    else()
        check_cxx_compiler_flag("-mcpu=native" COMPILER_SUPPORTS_MCPU)
        if(COMPILER_SUPPORTS_MCPU)
            set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mcpu=native")
        endif()
    endif()
endif()

set(RIBBON_SRC
    3rdparty/QWingRibbon/ribbon.cpp
    3rdparty/QWingRibbon/ribbon.h
    3rdparty/QWingRibbon/ribbonbuttongroup.cpp
    3rdparty/QWingRibbon/ribbonbuttongroup.h
    3rdparty/QWingRibbon/ribbonbuttongroup.ui
    3rdparty/QWingRibbon/ribbontabcontent.cpp
    3rdparty/QWingRibbon/ribbontabcontent.h
    3rdparty/QWingRibbon/ribbontabcontent.ui)

set(COLOR_PICKER_SRC
    src/control/qcolorpicker_slider.cpp
    src/control/qcolorpicker_slider.hpp
    src/dialog/colorpickerdialog.cpp
    src/dialog/colorpickerdialog.h
    src/dialog/colorpickerdialog.ui)

set(DIALOG_SRC
    ${COLOR_PICKER_SRC}
    src/dialog/aboutsoftwaredialog.cpp
    src/dialog/aboutsoftwaredialog.h
    src/dialog/aboutsoftwaredialog.ui
    src/dialog/createreversedialog.cpp
    src/dialog/createreversedialog.h
    src/dialog/cropgifdialog.cpp
    src/dialog/cropgifdialog.h
    src/dialog/exportdialog.cpp
    src/dialog/exportdialog.h
    src/dialog/fileinfodialog.cpp
    src/dialog/fileinfodialog.h
    src/dialog/framefitdialog.cpp
    src/dialog/framefitdialog.h
    src/dialog/framefitdialog.ui
    src/dialog/gifsavedialog.cpp
    src/dialog/gifeffectdialog.cpp
    src/dialog/gifeffectdialog.h
    src/dialog/gifeffectdialog.ui
    src/dialog/mainwindoweffects.cpp
    src/dialog/gifsavedialog.h
    src/dialog/mainwindow.cpp
    src/dialog/mainwindowdrawing.cpp
    src/dialog/mainwindowlayers.cpp
    src/dialog/mainwindow.h
    src/dialog/newdialog.cpp
    src/dialog/newdialog.h
    src/dialog/newdialog.ui
    src/dialog/reduceframedialog.cpp
    src/dialog/reduceframedialog.h
    src/dialog/scalegifdialog.cpp
    src/dialog/scalegifdialog.h
    src/dialog/textformatform.cpp
    src/dialog/textformatform.h
    src/dialog/textformatform.ui)

set(GIF_FILE_SRC
    src/class/file/giffile.cpp
    src/class/file/giffile.h
    src/class/file/gifframe.cpp
    src/class/file/gifframe.h
    src/class/file/gifframesource.cpp
    src/class/file/gifframesource.h
    src/class/file/gifframeeffects.cpp
    src/class/file/gifframeeffects.h
    src/class/file/gifwriter.cpp
    src/class/file/gifwriter.h)

set(THEME_SRC
    src/class/settings/themeiconstyle.cpp
    src/class/settings/themeiconstyle.h
    src/class/settings/thememanager.cpp
    src/class/settings/thememanager.h
    src/class/settings/themestylesheet.cpp
    src/class/settings/themestylesheet.h)

set(EDITOR_SRC
    src/control/editor/gifeditor.cpp
    src/control/editor/gifeditordrawing.cpp
    src/control/editor/gifeditorlayers.cpp
    src/control/editor/gifeditortransform.cpp
    src/control/editor/drawingitem.h
    src/control/editor/gifeditor.h
    src/control/editor/gifeditorscene.cpp
    src/control/editor/gifeditorscene.h
    src/control/editor/imagecropper/imagecropper.cpp
    src/control/editor/imagecropper/imagecropper.h
    src/control/editor/imagecropper/imagecropper_e.h
    src/control/editor/imagecropper/imagecropper_p.h)

set(CLS_SRC
    src/class/application/appmanager.cpp
    src/class/application/appmanager.h
    src/class/application/recentfilemanager.cpp
    src/class/application/recentfilemanager.h
    src/class/eventfilter.h
    src/class/file/clipboardhelper.cpp
    src/class/file/clipboardhelper.h
    ${GIF_FILE_SRC}
    src/class/settings/languagemanager.cpp
    src/class/settings/languagemanager.h
    src/class/settings/settingmanager.cpp
    src/class/settings/settingmanager.h
    src/class/settings/settings.h
    ${THEME_SRC}
    src/class/util/qkeysequences.cpp
    src/class/util/qkeysequences.h
    src/class/util/waitingloop.cpp
    src/class/util/waitingloop.h)

set(MODEL_SRC
    src/model/gifcontentmodel.cpp
    src/model/gifcontentmodel.h
    src/model/giflayer.cpp
    src/model/giflayer.h
    src/model/playgifmanager.cpp
    src/model/playgifmanager.h)

set(CONTROL_SRC
    src/control/editor/actionsidebar.cpp
    src/control/editor/actionsidebar.h
    src/control/editor/sidebarclosebutton.cpp
    src/control/editor/sidebarclosebutton.h
    src/control/editor/sidebarform.h
    src/control/editor/sidebarheader.cpp
    src/control/editor/sidebarheader.h
    src/control/editor/sidebarpreview.cpp
    src/control/editor/sidebarpreview.h
    src/control/common/aspectratiopixmaplabel.cpp
    src/control/common/aspectratiopixmaplabel.h
    src/control/common/imagesequencelist.cpp
    src/control/common/imagesequencelist.h
    src/control/common/toast.cpp
    src/control/common/toast.h
    src/control/delegate/picturedelegate.cpp
    src/control/delegate/picturedelegate.h
    src/control/editor/gifcontentgallery.cpp
    src/control/editor/gifcontentgallery.h
    ${EDITOR_SRC})

set(CMD_SRC
    src/command/layercommand.cpp
    src/command/layercommand.h
    src/command/undocommand.h
    src/command/undocommand.cpp
    src/command/cropimagecommand.cpp
    src/command/cropimagecommand.h
    src/command/delayframecommand.cpp
    src/command/delayframecommand.h
    src/command/delframedircommand.cpp
    src/command/delframedircommand.h
    src/command/flipframecommand.cpp
    src/command/flipframecommand.h
    src/command/insertframecommand.cpp
    src/command/insertframecommand.h
    src/command/moveframecommand.cpp
    src/command/moveframecommand.h
    src/command/reduceframecommand.cpp
    src/command/reduceframecommand.h
    src/command/removeframecommand.cpp
    src/command/removeframecommand.h
    src/command/replaceframecommand.cpp
    src/command/replaceframecommand.h
    src/command/reverseframecommand.cpp
    src/command/reverseframecommand.h
    src/command/rotateframecommand.cpp
    src/command/rotateframecommand.h
    src/command/scaleframecommand.cpp
    src/command/scaleframecommand.h)

set(SET_SRC
    src/settings/editorsettingdialog.cpp src/settings/editorsettingdialog.h
    src/settings/editorsettingdialog.ui)

set(PROJECT_SOURCES
    src/main.cpp
    ${DIALOG_SRC}
    ${CLS_SRC}
    ${MODEL_SRC}
    ${CONTROL_SRC}
    ${SET_SRC}
    ${CMD_SRC}
    ${WIDGET_FRAME_SRC}
    ${RIBBON_SRC}
    src/utilities.h
    src/dbghelper.h
    resources.qrc
    src/define.h
    theme/breeze.qrc)

set(TRANSLATION_FILES lang/WingGifEditor2_zh_CN.ts lang/WingGifEditor2_zh_TW.ts)

if(WIN32)
    set(app_icon_resource_windows "${CMAKE_CURRENT_SOURCE_DIR}/favicon.rc")
endif()
qt_add_executable(WingGifEditor2 MANUAL_FINALIZATION ${PROJECT_SOURCES}
                  ${app_icon_resource_windows})
if(APPLE)
    set_source_files_properties(images/WingGifEditor2.icns
                                PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(WingGifEditor2 PRIVATE images/WingGifEditor2.icns)
endif()
qt_add_translations(WingGifEditor2 TS_FILES ${TRANSLATION_FILES}
                    RESOURCE_PREFIX "/i18n")

target_include_directories(
    ${CMAKE_PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty"
                                  "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(WINGGIF_USE_FRAMELESS)
    target_link_libraries(
        WingGifEditor2 PRIVATE Qt6::Widgets Qt6::Concurrent Qt6::Svg Qt6::Xml
                               gif_object_lib QWKCore QWKWidgets)
else()
    target_link_libraries(WingGifEditor2 PRIVATE Qt6::Widgets Qt6::Concurrent
                                                 Qt6::Svg Qt6::Xml gif_object_lib)
endif()

if(Qt6_VERSION VERSION_GREATER_EQUAL 6.7.0)
    target_compile_definitions(
        WingGifEditor2
        PRIVATE QT_NO_CONTEXTLESS_CONNECT QT_RESTRICTED_CAST_FROM_ASCII
                QT_NO_CAST_TO_ASCII)
endif()

# for QString contraction optimization
target_compile_definitions(WingGifEditor2 PRIVATE QT_USE_QSTRINGBUILDER)

set_target_properties(
    WingGifEditor2
    PROPERTIES MACOSX_BUNDLE_GUI_IDENTIFIER com.wingsummer.winggifeditor2
               MACOSX_BUNDLE_ICON_FILE WingGifEditor2.icns
               MACOSX_BUNDLE_BUNDLE_VERSION ${WINGGIF_NUMERIC_VERSION}
               MACOSX_BUNDLE_SHORT_VERSION_STRING ${WINGGIF_NUMERIC_VERSION}
               MACOSX_BUNDLE TRUE
               WIN32_EXECUTABLE TRUE)

qt_finalize_executable(WingGifEditor2)

install(
    TARGETS WingGifEditor2
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin)
if(UNIX AND NOT APPLE)
    include(GNUInstallDirs)
    install(FILES packaging/com.wingsummer.winggifeditor2.desktop
            DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES packaging/com.wingsummer.winggifeditor2.metainfo.xml
            DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo")
    install(
        FILES images/icon.svg
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps"
        RENAME com.wingsummer.winggifeditor2.svg)
endif()

option(WINGGIF_BUILD_TESTS "Build WingGifEditor2 tests" OFF)
if(WINGGIF_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(gifroundtrip tests/gifroundtrip.cpp ${GIF_FILE_SRC})
    target_include_directories(gifroundtrip PRIVATE src 3rdparty)
    target_link_libraries(gifroundtrip PRIVATE Qt6::Gui Qt6::Test
                                               gif_object_lib)
    add_test(NAME gifroundtrip COMMAND gifroundtrip)

    add_executable(
        gifeditortest
        tests/gifeditortest.cpp
        ${COLOR_PICKER_SRC}
        resources.qrc
        theme/breeze.qrc
        ${CMD_SRC}
        ${EDITOR_SRC}
        ${GIF_FILE_SRC}
        ${THEME_SRC}
        src/class/file/clipboardhelper.cpp
        src/model/gifcontentmodel.cpp
        src/model/giflayer.cpp)
    target_include_directories(gifeditortest PRIVATE src 3rdparty)
    target_link_libraries(gifeditortest PRIVATE Qt6::Widgets Qt6::Concurrent
                            Qt6::Test Qt6::Svg Qt6::Xml gif_object_lib)
    add_test(NAME gifeditortest COMMAND gifeditortest)
    set_tests_properties(gifeditortest PROPERTIES ENVIRONMENT
                                                  "QT_QPA_PLATFORM=offscreen")

    add_executable(
        imagecroppertest
        tests/imagecroppertest.cpp
        src/control/editor/imagecropper/imagecropper.cpp
        src/control/editor/imagecropper/imagecropper.h)
    target_include_directories(imagecroppertest PRIVATE src)
    target_link_libraries(imagecroppertest PRIVATE Qt6::Widgets Qt6::Test)
    add_test(NAME imagecroppertest COMMAND imagecroppertest)
    set_tests_properties(imagecroppertest PROPERTIES ENVIRONMENT
                                                    "QT_QPA_PLATFORM=offscreen")
endif()
