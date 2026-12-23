add_executable(MiniMuxTest
  MiniMuxTest.cpp
  ${REPO_ROOT}/lib/MiniMux/MiniMux.cpp
)

target_include_directories(MiniMuxTest PRIVATE
  ${REPO_ROOT}/lib/MiniMux
)

target_link_libraries(MiniMuxTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(MiniMuxTest)
