add_executable(scxloadout main.cpp fps.h fps.cpp)
target_link_libraries(scxloadout PRIVATE sccore)
sc_set_warnings(scxloadout)
