cmake_minimum_required(VERSION 3.20)

project(HospitalManagement)

set(CMAKE_CXX_STANDARD 17)

set(MYSQL_ROOT
    "C:/Program Files/MySQL/MySQL Server 26.10"
)

add_executable(HospitalManagement
    hospital.cpp
    Database.cpp
)

find_package(httplib CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

target_include_directories(
    HospitalManagement PRIVATE
    "${MYSQL_ROOT}/include"
)

target_link_libraries(
    HospitalManagement PRIVATE
    "${MYSQL_ROOT}/lib/libmysql.lib"
    httplib::httplib
    nlohmann_json::nlohmann_json
)

target_compile_definitions(
    HospitalManagement PRIVATE
    HOSPITAL_FRONTEND_DIR="${CMAKE_CURRENT_SOURCE_DIR}/frontend"
)

add_custom_command(TARGET HospitalManagement POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${MYSQL_ROOT}/lib/libmysql.dll"
        "${MYSQL_ROOT}/bin/libssl-3-x64.dll"
        "${MYSQL_ROOT}/bin/libcrypto-3-x64.dll"
        "$<TARGET_FILE_DIR:HospitalManagement>"
)