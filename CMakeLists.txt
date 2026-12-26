project(sql_next)

set(LIB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib)
set(INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)

set(INSTALL_PLUGINDIR ${CMAKE_BINARY_DIR}/plugins CACHE PATH "" FORCE)
set(PLUGIN_CACHING_SHA2_PASSWORD STATIC CACHE STRING "" FORCE)

if (WIN32)
    add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX NOGDI)
endif()

add_subdirectory(${LIB_DIR}/hiredis)
add_subdirectory(${LIB_DIR}/SQLiteCpp)
add_subdirectory(${LIB_DIR}/yaml-cpp)
add_subdirectory(${LIB_DIR}/mariadb-connector-c)

set(MARIADB_INCLUDE_DIR ${CMAKE_CURRENT_BINARY_DIR}/lib/mariadb-connector-c/include)

add_subdirectory(src)
