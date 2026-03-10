add_executable(test 
    
)

target_sources(test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp"
)

target_include_directories(test PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(test
    common_lib)

install(
    TARGETS test
)