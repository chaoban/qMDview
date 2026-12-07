# ============================================================================
#  qMDView 回歸測試（Qt Test + CTest）
#
#  只有在 -DQMDVIEW_BUILD_TESTS=ON 時才會建置；平常的 build_installer.bat 不受影響。
#  一般用法：在檔案總管雙擊專案根目錄的 run_tests.bat，結果寫到 dist\test_results.log。
#
#  架構：
#    qmdview_core  — 把 src/ 除了 main.cpp 以外的程式碼編成靜態函式庫，所有測試共用
#    tst_<模組>    — 每個模組一個測試執行檔（對應 MODULES.md 的模組編號）
#
#  新增測試：寫 tests/tst_xxx.cpp，再在下面加一行 qmdview_add_test(tst_xxx)
# ============================================================================

find_package(Qt6 REQUIRED COMPONENTS Test)

set(QMDVIEW_SRC ${PROJECT_SOURCE_DIR}/src)

add_library(qmdview_core STATIC
    ${QMDVIEW_SRC}/mainwindow.h
    ${QMDVIEW_SRC}/mainwindow.cpp
    ${QMDVIEW_SRC}/mainwindow.ui
    ${QMDVIEW_SRC}/documenttab.h
    ${QMDVIEW_SRC}/documenttab.cpp
    ${QMDVIEW_SRC}/singleinstance.h
    ${QMDVIEW_SRC}/singleinstance.cpp
    ${QMDVIEW_SRC}/markdownview.h
    ${QMDVIEW_SRC}/markdownview.cpp
    ${QMDVIEW_SRC}/markdownstyler.h
    ${QMDVIEW_SRC}/markdownstyler.cpp
    ${QMDVIEW_SRC}/markdownhighlighter.h
    ${QMDVIEW_SRC}/markdownhighlighter.cpp
    ${QMDVIEW_SRC}/tocwidget.h
    ${QMDVIEW_SRC}/tocwidget.cpp
    ${QMDVIEW_SRC}/findbar.h
    ${QMDVIEW_SRC}/findbar.cpp
    ${QMDVIEW_SRC}/aboutdialog.h
    ${QMDVIEW_SRC}/aboutdialog.cpp
    ${QMDVIEW_SRC}/textfileio.h
    ${QMDVIEW_SRC}/textfileio.cpp
    ${QMDVIEW_SRC}/uilanguage.h
    ${QMDVIEW_SRC}/uilanguage.cpp
)
set_target_properties(qmdview_core PROPERTIES
    AUTOMOC ON
    AUTOUIC ON
    AUTOUIC_SEARCH_PATHS ${QMDVIEW_SRC}
)
target_include_directories(qmdview_core PUBLIC ${QMDVIEW_SRC})
target_link_libraries(qmdview_core PUBLIC Qt6::Widgets Qt6::Network)
if(WIN32)
    target_link_libraries(qmdview_core PUBLIC user32)
endif()
target_compile_definitions(qmdview_core PUBLIC
    APP_VERSION="${PROJECT_VERSION}"
    APP_PUBLISHER="${APP_PUBLISHER}"
    APP_COPYRIGHT_YEAR="${APP_COPYRIGHT_YEAR}"
    APP_CONTACT_EMAIL="${APP_CONTACT_EMAIL}"
)
if(MSVC)
    target_compile_options(qmdview_core PUBLIC /utf-8)
endif()

# 每個測試：一個執行檔＋一個 CTest 項目。
# 以 offscreen 平台執行：不會跳出視窗，也不會搶走滑鼠／鍵盤焦點。
function(qmdview_add_test name)
    qt_add_executable(${name} ${name}.cpp testutil.h ${ARGN})
    set_target_properties(${name} PROPERTIES AUTOMOC ON AUTORCC ON)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(${name} PRIVATE qmdview_core Qt6::Test)
    target_compile_definitions(${name} PRIVATE
        QMDVIEW_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    )
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 120
    )
endfunction()

set(QMDVIEW_QRC ${PROJECT_SOURCE_DIR}/resources/resources.qrc)

qmdview_add_test(tst_textfileio)         # M1  TextFileIO
qmdview_add_test(tst_markdownview)       # M2  MarkdownView（含 <br> 前處理、front matter、標題、連結、圖片）
qmdview_add_test(tst_markdownstyler)     # M3  MarkdownStyler
qmdview_add_test(tst_markdownhighlighter) # M4  MarkdownHighlighter
qmdview_add_test(tst_tocwidget)          # M5  TocWidget
qmdview_add_test(tst_findbar)            # M6  FindBar
qmdview_add_test(tst_documenttab)        # M7  DocumentTab
qmdview_add_test(tst_singleinstance)     # M8  SingleInstance
qmdview_add_test(tst_uilanguage)         # M9  UiLanguage＋翻譯完整性
qmdview_add_test(tst_aboutdialog ${QMDVIEW_QRC})  # M10 AboutDialog
qmdview_add_test(tst_mainwindow ${QMDVIEW_QRC})   # M11 MainWindow（整合測試）

# 翻譯：把 .ts 編成 .qm 嵌入 tst_uilanguage（只跑 lrelease，不會改動 .ts）
qt_add_lrelease(tst_uilanguage
    TS_FILES ${PROJECT_SOURCE_DIR}/translations/qMDView_en.ts
    QM_FILES_OUTPUT_VARIABLE qmdview_test_qm
)
qt_add_resources(tst_uilanguage "test_i18n"
    PREFIX "/i18n"
    BASE ${CMAKE_CURRENT_BINARY_DIR}
    FILES ${qmdview_test_qm}
)
# 翻譯完整性：在暫存資料夾用 lupdate 掃描 src/，檢查每個 tr() 字串都有英文翻譯
target_compile_definitions(tst_uilanguage PRIVATE
    QMDVIEW_LUPDATE="$<TARGET_FILE:Qt6::lupdate>"
)
