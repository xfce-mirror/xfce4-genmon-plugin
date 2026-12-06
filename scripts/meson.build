scripts = [
  'datetime',
  'dkspuse',
  'genmon-music',
  'gmail',
  'migrate_to_xfconf.sh',
  'monBandwidth',
  'monBat',
  'monCores',
  'monCPU',
  'monUSB',
  'monWIFI',
  'sysstat',
  'weather',
  'yahtzee',
]

scripts += configure_file(
  configuration: configuration_data({
    'OPEN_CMD': open_cmd,
  }),
  input: 'googcal.in',
  output: 'googcal',
  install: false,
)

scripts_dir = get_option('prefix') / get_option('datadir') / 'xfce4' / 'genmon' / 'scripts'

foreach script : scripts
  install_data(
    script,
    install_dir: scripts_dir,
  )
endforeach

# Dice images for the yahtzee script
install_data(
  'dice/1.png', 'dice/2.png', 'dice/3.png', 'dice/4.png', 'dice/5.png', 'dice/6.png',
  install_dir: scripts_dir / 'dice',
)
