project('doom-baremetal', 'c',
  version: '1.10',
  default_options: [
    'c_std=gnu89',
    'warning_level=1',
  ]
)

# Source directory
doom_src = 'linuxdoom-1.10'

# Core DOOM sources (platform-independent)
doom_core_sources = files(
  doom_src / 'doomdef.c',
  doom_src / 'doomstat.c',
  doom_src / 'dstrings.c',
  doom_src / 'tables.c',
  doom_src / 'f_finale.c',
  doom_src / 'f_wipe.c',
  doom_src / 'd_main.c',
  doom_src / 'd_net.c',
  doom_src / 'd_items.c',
  doom_src / 'g_game.c',
  doom_src / 'm_menu.c',
  doom_src / 'm_misc.c',
  doom_src / 'm_argv.c',
  doom_src / 'm_bbox.c',
  doom_src / 'm_fixed.c',
  doom_src / 'm_swap.c',
  doom_src / 'm_cheat.c',
  doom_src / 'm_random.c',
  doom_src / 'am_map.c',
  doom_src / 'p_ceilng.c',
  doom_src / 'p_doors.c',
  doom_src / 'p_enemy.c',
  doom_src / 'p_floor.c',
  doom_src / 'p_inter.c',
  doom_src / 'p_lights.c',
  doom_src / 'p_map.c',
  doom_src / 'p_maputl.c',
  doom_src / 'p_plats.c',
  doom_src / 'p_pspr.c',
  doom_src / 'p_setup.c',
  doom_src / 'p_sight.c',
  doom_src / 'p_spec.c',
  doom_src / 'p_switch.c',
  doom_src / 'p_mobj.c',
  doom_src / 'p_telept.c',
  doom_src / 'p_tick.c',
  doom_src / 'p_saveg.c',
  doom_src / 'p_user.c',
  doom_src / 'r_bsp.c',
  doom_src / 'r_data.c',
  doom_src / 'r_draw.c',
  doom_src / 'r_main.c',
  doom_src / 'r_plane.c',
  doom_src / 'r_segs.c',
  doom_src / 'r_sky.c',
  doom_src / 'r_things.c',
  # w_wad.c replaced by baremetal/w_wad_embedded.c for embedded WAD support
  doom_src / 'wi_stuff.c',
  doom_src / 'v_video.c',
  doom_src / 'st_lib.c',
  doom_src / 'st_stuff.c',
  doom_src / 'hu_stuff.c',
  doom_src / 'hu_lib.c',
  doom_src / 's_sound.c',
  doom_src / 'z_zone.c',
  doom_src / 'info.c',
  doom_src / 'sounds.c',
)

# Baremetal platform C sources (replaces i_*.c and i_main.c)
baremetal_c_sources = files(
  'baremetal/syscalls.c',
  'baremetal/i_main_baremetal.c',
  'baremetal/i_system_baremetal.c',
  'baremetal/i_video_stub.c',
  'baremetal/i_sound_stub.c',
  'baremetal/i_net_stub.c',
  'baremetal/w_wad_embedded.c',
  'baremetal/ramfb.c',
)

# Compile startup assembly separately to avoid C header includes
cc = meson.get_compiler('c')
crt0_obj = custom_target('crt0',
  input: 'baremetal/crt0.S',
  output: 'crt0.o',
  command: [cc.cmd_array()[0],
    '--target=riscv32-none-elf',
    '-march=rv32imacv',
    '-mabi=ilp32',
    '-c', '@INPUT@',
    '-o', '@OUTPUT@']
)

# Embed WAD file as object file
# WAD_PATH should be set by the build system (Nix)
wad_path = get_option('wad_path')
objcopy_prog = find_program('llvm-objcopy', 'objcopy')

# First copy WAD to build dir with known name, then convert to object
# This ensures consistent symbol names regardless of source path
wad_copy = custom_target('doom_wad_copy',
  input: wad_path,
  output: 'doom.wad',
  command: ['cp', '@INPUT@', '@OUTPUT@']
)

wad_obj = custom_target('doom_wad_obj',
  input: wad_copy,
  output: 'doom.wad.o',
  command: [objcopy_prog,
    '-I', 'binary',
    '-O', 'elf32-littleriscv',
    '-B', 'riscv',
    '--rename-section', '.data=.rodata,alloc,load,readonly,data,contents',
    '@INPUT@', '@OUTPUT@']
)

# Include directories
doom_inc = include_directories(doom_src, 'baremetal')

# Get newlib path from environment or use a default
newlib_path = get_option('newlib_path')
if newlib_path == ''
  newlib_path = run_command('sh', '-c', 'echo $NEWLIB_PATH', check: false).stdout().strip()
endif

# Compiler and linker arguments
add_project_arguments(
  '-I' + doom_src,
  '-I' + 'baremetal',
  '-include', 'baremetal/platform.h',
  language: 'c'
)

if newlib_path != ''
  add_project_arguments(
    '-I' + newlib_path / 'riscv32-none-elf/include',
    language: 'c'
  )
  add_project_link_arguments(
    '-L' + newlib_path / 'riscv32-none-elf/lib',
    language: 'c'
  )
endif

# Linker script
linker_script = meson.current_source_dir() / 'baremetal/linker.ld'
add_project_link_arguments(
  '-T' + linker_script,
  language: 'c'
)

# Libraries to link (we provide our own runtime stubs in syscalls.c)
link_libs = ['-lc', '-lm']

# Build the ELF executable
doom_elf = executable('doom',
  doom_core_sources,
  baremetal_c_sources,
  crt0_obj,
  wad_obj,
  include_directories: doom_inc,
  link_args: link_libs,
  name_suffix: 'elf',
)

# Generate binary output
objcopy = find_program('llvm-objcopy', 'objcopy', required: false)
if objcopy.found()
  custom_target('doom.bin',
    input: doom_elf,
    output: 'doom.bin',
    command: [objcopy, '-O', 'binary', '@INPUT@', '@OUTPUT@'],
    build_by_default: true,
  )

  custom_target('doom.hex',
    input: doom_elf,
    output: 'doom.hex',
    command: [objcopy, '-O', 'ihex', '@INPUT@', '@OUTPUT@'],
    build_by_default: true,
  )
endif

# Screenshot test - run manually with:
#   python3 test/screenshot.py result/bin/doom.elf
# or:
#   python3 test/screenshot.py build/doom.elf
