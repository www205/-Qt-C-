cmake_minimum_required(VERSION 3.16)
project(chatroom LANGUAGES CXX)

# 两个子项目
add_subdirectory(socketsever)
add_subdirectory(socketclient)