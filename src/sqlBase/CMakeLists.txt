project(sqlBase)

add_library(
        ${PROJECT_NAME}
        STATIC
        sqlBase.cpp
)

target_link_libraries(
        ${PROJECT_NAME}
        PUBLIC
        mariadbclient
        hiredis
        SQLiteCpp
        yaml-cpp
)

target_include_directories(
        ${PROJECT_NAME}
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/..
        ${INCLUDE_DIR}
        ${LIB_DIR}/mariadb-connector-c/include
        ${MARIADB_INCLUDE_DIR}
)