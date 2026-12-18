cmake_minimum_required(VERSION 3.22)
project(layout_explorer)

# ---- Reflex Path ----
# To override REFLEX_DIR, pass:
#   cmake -B build -DREFLEX_DIR=/absolute/path/to/reflex

if(NOT REFLEX_DIR)
    get_filename_component(REFLEX_DIR "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
endif()

find_package(Reflex REQUIRED CONFIG
    PATHS "${REFLEX_DIR}/cmake"
    NO_DEFAULT_PATH
    # iOS sets CMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY, which re-roots PATHS
    # onto the SDK sysroot and never searches the real directory.
    NO_CMAKE_FIND_ROOT_PATH
)

# ---- App target ----
reflex_add_app(layout_explorer
    SOURCES
        ${REFLEX_DIR}/src/reflex_ext.cpp
        code/app.cpp
        code/entry.cpp
        code/inspector.cpp
        code/resources.cpp
        code/view.cpp
    NAME               "Layout Explorer"
    VENDOR             "Reflex++"
    PACKAGE_ID_VENDOR  "reflex"
    PACKAGE_ID_PRODUCT "layoutexplorer"
)
