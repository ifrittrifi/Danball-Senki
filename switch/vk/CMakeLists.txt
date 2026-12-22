cmake_minimum_required(VERSION 3.20)
project(danball_senki_vk C CXX)
# MESABO2_ROOT: folder repo MesaBO2-Switch. MESA_SDK: keluaran tools/fetch-sdk.sh.
include(${MESABO2_ROOT}/cmake/MesaBO2Switch.cmake)
add_executable(Danball-Senki-vk main.cpp)
target_link_libraries(Danball-Senki-vk PRIVATE MesaBO2::Runtime)
nx_generate_nacp(vk.nacp NAME "Danball Senki W (Vulkan)" AUTHOR "homebrew" VERSION "0.1")
nx_create_nro(Danball-Senki-vk NACP vk.nacp ICON ${CMAKE_CURRENT_LIST_DIR}/../icon.jpg)
