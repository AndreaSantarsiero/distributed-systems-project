add_executable(broker_app
    main.cpp
)

target_link_libraries(broker_app
    PRIVATE
        common_lib
)

# Ensure it uses C++20 if not inherited
target_compile_features(broker_app PRIVATE cxx_std_20)
