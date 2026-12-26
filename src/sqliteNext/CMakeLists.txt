project(sqliteNext)

add_library(
        ${PROJECT_NAME}
        STATIC
        sqliteNext.cpp
)

target_link_libraries(
        ${PROJECT_NAME}
        PRIVATE
        sqlBase
)

target_include_directories(
        ${PROJECT_NAME}
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/..
        ${INCLUDE_DIR}
)

target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_17)
