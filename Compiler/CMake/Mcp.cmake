add_library(genesis-mcp ../mcp/session.cpp)
target_include_directories(genesis-mcp PUBLIC ../mcp)
target_link_libraries(genesis-mcp PUBLIC genesis)
add_library(genesis-link ../mcp/connection.cpp)
target_link_libraries(genesis-link PUBLIC genesis-mcp PRIVATE Qt6::Network)

add_executable(deylam-genesis-mcp ../mcp/main.cpp)
target_link_libraries(deylam-genesis-mcp PRIVATE genesis-link Qt6::Network)
