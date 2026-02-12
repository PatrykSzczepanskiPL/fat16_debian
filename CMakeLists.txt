#
# DANTE :: System Automatycznych Testów Jednostkowych oraz Akceptacyjnych
# Tomasz Jaworski, 2018-2020
#
# Plik wygenerowany automatycznie
# Znacznik czasowy: 2026-01-08 17:43:02.809321
#

cmake_minimum_required(VERSION 3.17)
project(project1 C)

# Przyjmij standard C11
set(CMAKE_C_STANDARD 11)

# Ustaw opcje kompilatora (z raportu Dante)
add_compile_options(
      "-xc"
      "-Wextra"
      "-D_ANSI_OUTPUT"
      "-Wall"
      "-ggdb3"
      "-fdiagnostics-color"
      "-fmax-errors=5"
      "-Wno-error=implicit-fallthrough"
      "-Wno-parentheses"
      "-std=c11"
      "-pedantic"
      "-Werror=vla"
      "-Wno-error=parentheses"
      "-Werror"
      "-DINSIDE_DANTE"
      "-D_GNU_SOURCE"
      "-Wno-error=unused-parameter"

)

# Ustaw opcje konsolidatora (z raportu Dante)
add_link_options(
        "-Wl,-wrap,main"
        "-Wl,-Map=main.map"
        "-ggdb3"
        "-Wl,-cref"
)

# Utwórz target 'project1' i dodaj do niego pliki źródlowe:
add_executable(project1
        "directory.c"
        "disk.c"
        "file.c"
        "main.c"
        "volume.c"
        "unit_helper_v2.c"
        "unit_test_v2.c"
        "rdebug.c"
)

# Dołącz niezbędne biblioteki
target_link_libraries(project1
        "m"
)