scripts = [
  'datetime',
  'dkspuse',
  'genmon-music',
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
