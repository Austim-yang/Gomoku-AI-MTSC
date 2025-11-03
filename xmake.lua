add_rules("mode.debug", "mode.release")

set_project("xmake-template")
set_version("0.0.1")
set_languages("c++20")

add_requires("fmt", "raylib")
add_requires("imgui", {configs = {opengl3 = true, freetype = true}})
includes("third_party/rlImgui")

target("xmake-template")
    set_kind("binary")
    add_files("src/*.cpp")
    add_includedirs("include", {public = true})
    -- add_files("assets/**", {copy_files_to = "$(targetdir)/assets"})
    -- add_files("shaders/**", {copy_files_to = "$(targetdir)/shaders"})
    add_packages("fmt", "raylib", "imgui")
    add_deps("rlimgui")

