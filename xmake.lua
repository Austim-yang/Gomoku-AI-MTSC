add_rules("mode.debug", "mode.release")

set_project("xmake-template")
set_version("0.0.1")
set_languages("c++20")

add_requires("fmt", {configs = {shared = false}})
add_requires("raylib", {configs = {shared = false}}) 
add_requires("imgui", {configs = {shared = false, opengl3 = true, freetype = true}})
includes("third_party/rlImgui")
includes("@builtin/xpack")  

target("GomokuAI")
    set_kind("binary")
    add_files("src/*.cpp")
    add_includedirs("include", {public = true})
    -- add_files("assets/**", {copy_files_to = "$(targetdir)/assets"})
    -- add_files("shaders/**", {copy_files_to = "$(targetdir)/shaders"})
    add_packages("fmt", "raylib", "imgui")
    add_deps("rlimgui")

xpack("Gomoku-MCTS-AI")
    set_formats("zip")
    set_title("Gomoku-MCTS-AI")
    set_author("Austim")
    set_description("Gomoku-MCTS-AI with heuristic")
    add_targets("GomokuAI")


--  xmake f -p mingw --sdk=D:\llvm-mingw -a x86_64 -c
--  xmake f -p mingw --sdk=D:\llvm-mingw -a x86_64 -c --mode=release --kind=static