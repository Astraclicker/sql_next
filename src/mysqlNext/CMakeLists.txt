project(mysqlNext)

add_library(
        ${PROJECT_NAME}
        STATIC
        mysqlNext.cpp
)

target_link_libraries(
        ${PROJECT_NAME}
        PUBLIC
        sqlBase
)

target_include_directories(
        ${PROJECT_NAME}
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/..
        ${INCLUDE_DIR}
        ${LIB_DIR}/mariadb-connector-c/include
        ${MARIADB_INCLUDE_DIR}
)

target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_17)
