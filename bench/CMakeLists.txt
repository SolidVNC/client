# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
set(core_support ${solidvnc_core_SOURCE_DIR}/tests/support)
add_executable(bench_scaler bench_scaler.cpp ${core_support}/screens.cpp)
target_include_directories(bench_scaler PRIVATE ${core_support})
target_link_libraries(bench_scaler PRIVATE solidvnc_viewer)
solidvnc_options(bench_scaler)

add_executable(bench_computers bench_computers.cpp)
target_link_libraries(bench_computers PRIVATE solidvnc_viewer)
solidvnc_options(bench_computers)

# This program does not use solidvnc_viewer, which replaces malloc() on DOS.
add_executable(bench_heap bench_heap.cpp ${PROJECT_SOURCE_DIR}/src/dos/block_heap.cpp)
target_include_directories(bench_heap PRIVATE ${PROJECT_SOURCE_DIR}/src)
solidvnc_options(bench_heap)

add_executable(bench_pages bench_pages.cpp)
target_link_libraries(bench_pages PRIVATE solidvnc_viewer)
solidvnc_options(bench_pages)
