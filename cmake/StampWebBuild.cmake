# Runs after the web build links: stamps index.html with a hash of the
# output so index.js, index.wasm and index.data are fetched as one set.
# Usage: cmake -DOUT_DIR=<dir> -P StampWebBuild.cmake
file(MD5 "${OUT_DIR}/index.js" h_js)
file(MD5 "${OUT_DIR}/index.wasm" h_wasm)
file(MD5 "${OUT_DIR}/index.data" h_data)
string(MD5 h "${h_js}${h_wasm}${h_data}")
string(SUBSTRING "${h}" 0 10 h)
file(READ "${OUT_DIR}/index.html" html)
string(REPLACE "__SS_BUILD__" "${h}" html "${html}")
string(REGEX REPLACE "src=\"?index\\.js(\\?v=[0-9a-f]+)?\"?" "src=\"index.js?v=${h}\"" html "${html}")
file(WRITE "${OUT_DIR}/index.html" "${html}")
message(STATUS "Web build stamped ${h}")
