project('deskwidgets', 'cpp',
  version: '1.0.0',
  default_options: [
    'cpp_std=c++20',
    'warning_level=2',
    'buildtype=release',
    'strip=true',
  ]
)

sqlite_dep = dependency('sqlite3')
json_glib_dep = dependency('json-glib-1.0')
glib_dep = dependency('glib-2.0')
cairo_dep = dependency('cairo')

core_sources = files(
  'src/core/date_util.cpp',
  'src/core/constancia_db.cpp',
  'src/core/pokemon.cpp',
  'src/core/constancia_service.cpp',
  'src/core/pomodoro_state.cpp',
  'src/core/rincon_state.cpp',
)

core_lib = static_library('deskwidgets_core',
  core_sources,
  dependencies: [sqlite_dep, json_glib_dep, glib_dep],
  include_directories: include_directories('src'),
)

test_core = executable('test_core',
  files('tests/test_core.cpp'),
  link_with: core_lib,
  dependencies: [sqlite_dep, json_glib_dep, glib_dep, cairo_dep],
  include_directories: include_directories('src'),
)

test('core unit tests', test_core)
