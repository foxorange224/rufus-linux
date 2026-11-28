# Minimal test suite. Kept deliberately small: a smoke test that needs
# nothing but Qt6, and one integration test that needs root and a loop
# device (it reports SKIP when it has neither).

add_executable(rufus_smoke_test smoke_test.cpp)
target_link_libraries(rufus_smoke_test PRIVATE
    rufus_core
    rufus_backend
    Qt6::Core
)
add_test(NAME rufus_smoke COMMAND rufus_smoke_test)

add_executable(rufus_integration_test integration_test.cpp)
target_link_libraries(rufus_integration_test PRIVATE
    rufus_backend
    rufus_worker
    rufus_core
    Qt6::Core
)
add_test(NAME rufus_loop_integration COMMAND rufus_integration_test)
set_tests_properties(rufus_loop_integration PROPERTIES
    SKIP_RETURN_CODE 77
    LABELS integration
)

set_tests_properties(rufus_smoke PROPERTIES LABELS smoke)
