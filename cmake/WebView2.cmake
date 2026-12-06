# Fetches the Microsoft.Web.WebView2 NuGet package (a zip) so JUCE can link WebView2 statically:
# the 3D stage then runs in Edge's engine (present on every Windows 10/11 machine). Without it,
# the plugin falls back to its built-in 2D stage.

set(TTA_WEBVIEW2_VERSION "1.0.1901.177")
set(TTA_WEBVIEW2_ROOT "${CMAKE_BINARY_DIR}/nuget")
set(TTA_WEBVIEW2_DIR "${TTA_WEBVIEW2_ROOT}/Microsoft.Web.WebView2.${TTA_WEBVIEW2_VERSION}")

if(NOT EXISTS "${TTA_WEBVIEW2_DIR}/build/native/include/WebView2.h")
    set(_pkg "${TTA_WEBVIEW2_ROOT}/webview2.nupkg")
    file(MAKE_DIRECTORY "${TTA_WEBVIEW2_DIR}")
    file(DOWNLOAD "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/${TTA_WEBVIEW2_VERSION}" "${_pkg}"
        STATUS _st TLS_VERIFY ON)
    list(GET _st 0 _code)
    if(_code EQUAL 0)
        file(ARCHIVE_EXTRACT INPUT "${_pkg}" DESTINATION "${TTA_WEBVIEW2_DIR}")
    else()
        message(WARNING "Could not download WebView2 (${_st}); the 3D stage will be unavailable on Windows.")
    endif()
endif()

if(EXISTS "${TTA_WEBVIEW2_DIR}/build/native/include/WebView2.h")
    set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${TTA_WEBVIEW2_ROOT}" CACHE PATH "" FORCE)
    set(TTA_HAVE_WEBVIEW2 TRUE)
else()
    set(TTA_HAVE_WEBVIEW2 FALSE)
endif()
