# uget - Download manager core library
# Static library containing plugins, task management, download logic

uget_sources = files(
  'UgetSequence.c',
  'UgetRpc.c',
  'UgetOption.c',
  'UgetData.c',
  'UgetFiles.c',
  'UgetNode.c',
  'UgetNode-compare.c',
  'UgetNode-filter.c',
  'UgetTask.c',
  'UgetHash.c',
  'UgetApp.c',
  'UgetEvent.c',
  'UgetPlugin.c',
  'UgetA2cf.c',
  'UgetCurl.c',
  'UgetAria2.c',
  'UgetResolver.c',
  'UgetProgram.c',
  'UgetUpdate.c',
  'UgetPluginCurl.c',
  'UgetPluginAria2.c',
  'UgetPluginAgent.c',
  'UgetPluginYtdlp.c',
  'UgetPluginEmpty.c',
)

if use_mega
  uget_sources += files('UgetPluginMega.c')
endif

# Add pwmd support if enabled
if have_libpwmd
  uget_sources += files('pwmd.c')
endif

uget_inc = include_directories('.')

uget_deps = [
  uglib_dep,
  glib_dep,
  gio_dep,
  threads_dep,
]

if have_libpwmd
  uget_deps += libpwmd_dep
endif

uget_lib = static_library('uget',
  uget_sources,
  include_directories: [uget_inc, config_inc],
  dependencies: uget_deps,
  c_args: ['-DNDEBUG'],
)

uget_dep = declare_dependency(
  link_with: uget_lib,
  include_directories: uget_inc,
)

# runs yt-dlp without a console window
if host_system == 'windows'
  executable('uget-run',
    'win32-run.c',
    win_subsystem: 'windows',
    install: true,
  )
endif
