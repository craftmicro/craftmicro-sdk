# Define project
project('craft',
        'cpp',
        default_options : [
            'buildtype=debugoptimized',
            'b_sanitize=none',
            'werror=false',
            'optimization=s',
            'cpp_std=c++14',
            'strip=true',
        ],
        version : '0.1.0',
        license : 'MIT',
)
add_project_arguments(
    language : 'cpp',
)

# SDK sources, built against the Arduino stand-in in ./arduino
sdk_files = run_command(
    'find', meson.current_source_dir() / '../src', '-name', '*.cpp',
    check: true
).stdout().strip().split('\n')

# Build tests
test_files = [
    './main.cpp',
    './arduino/Arduino.cpp',
    './data/Pixmap.cpp',
    './display/TileMapLayer.cpp',
    './display/Dirty.cpp',
    './display/LayeredSprite.cpp',
    './core/Messenger.cpp',
    './core/Tween.cpp',
    './display/World.cpp',
    './display/Render.cpp',
    './display/Shape.cpp',
    './display/Sprite.cpp',
    './graphics/AffineSpan.cpp',
    './graphics/Bitmap.cpp',
    './graphics/Color.cpp',
    './graphics/Rasteriser.cpp',
    './graphics/Resources.cpp',
    './input/Input.cpp',
    './utils/FixedPointMath.cpp',
    './utils/Math.cpp',
    './geom/ClipRect.cpp',
    './geom/Matrix.cpp',
    './utils/MemoryPool.cpp',
]
inc = include_directories(
    '.',
    './arduino',
    './../src'
)
tests = executable('craftUnitTests',
    test_files + sdk_files,
    include_directories: [inc, include_directories('./../examples')]
)

# Render benchmark (run manually: ./build/craftBenchmark)
benchmark_exe = executable('craftBenchmark',
    ['./benchmark/main.cpp', './arduino/Arduino.cpp'] + sdk_files,
    include_directories: [inc, include_directories('./../examples')]
)

# Run tests
test(
    'Unit Tests',
    tests,
    args : ['--success']
)
