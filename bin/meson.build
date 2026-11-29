if golang.found()
    subdir('FvwmPrompt')
endif

FvwmCommand = configure_file(
    input: 'FvwmCommand.in',
    output: 'FvwmCommand',
    configuration: file_config,
    install: true,
    install_dir: bindir,
    install_mode: install_mask_755,
)

ykwm_read_xresource_colors = executable(
    'ykwm-read-xresource-colors',
    'ykwm-read-xresource-colors.c',
    include_directories: includedirs,
    link_with: libfvwm3,
    dependencies: all_found_deps,
    install: true,
)

ykwm_animation_speed = install_data(
    'ykwm-animation-speed',
    install_dir: bindir,
    install_mode: install_mask_755,
)

# We should tighten up the dependencies here, but for now we'll just use all_found_deps.
fvwm_root = executable(
    'fvwm-root',
    'fvwm-root.c',
    include_directories: includedirs,
    link_with: libfvwm3,
    dependencies: all_found_deps,
    install: true,
)

ykwm_applications_menu = executable(
    'ykwm-applications-menu',
    'ykwm-applications-menu.c',
    include_directories: includedirs,
    link_with: libfvwm3,
    dependencies: all_found_deps,
    install: true,
)

ykwm_preferences_menu = executable(
    'ykwm-preferences-menu',
    'ykwm-preferences-menu.c',
    include_directories: includedirs,
    link_with: libfvwm3,
    dependencies: all_found_deps,
    install: true,
)

ykwm_crash_screen = executable(
    'ykwm-crash-screen',
    'ykwm-crash-screen.c',
    include_directories: includedirs,
    link_with: libfvwm3,
    dependencies: all_found_deps,
    install: true,
)

ykwm_session_dialog = executable(
    'ykwm-session-dialog',
    'ykwm-session-dialog.c',
    include_directories: includedirs,
    link_with: libfvwm3,
    dependencies: all_found_deps,
    install: true,
)

fvwm_perllib = configure_file(
    input: 'fvwm-perllib.in',
    output: 'fvwm-perllib',
    configuration: file_config,
    install: true,
    install_dir: bindir,
    install_mode: install_mask_755,
)

fvwm_convert = configure_file(
    input: 'fvwm-convert-2.6.in',
    output: 'fvwm-convert-2.6',
    configuration: file_config,
    install: true,
    install_dir: bindir,
    install_mode: install_mask_755,
)

fvwm_menu_xlock = configure_file(
    input: 'fvwm-menu-xlock.in',
    output: 'fvwm-menu-xlock',
    configuration: file_config,
    install: true,
    install_dir: bindir,
    install_mode: install_mask_755,
)

fvwm_menu_directory = configure_file(
    input: 'fvwm-menu-directory.in',
    output: 'fvwm-menu-directory',
    configuration: file_config,
    install: true,
    install_dir: bindir,
    install_mode: install_mask_755,
)

fvwm_menu_desktop = configure_file(
    input: 'fvwm-menu-desktop.in',
    output: 'fvwm-menu-desktop',
    configuration: file_config,
    install: true,
    install_dir: bindir,
    install_mode: install_mask_755,
)

config_data = install_data(
    'fvwm-menu-desktop-config.fpl',
    install_dir: fvwm_datadir,
)
