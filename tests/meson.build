test_output_parser = executable(
  'test-output-parser',
  [
    'test-output-parser.c',
    '..' / 'panel-plugin' / 'output_parser.c',
  ],
  include_directories: [
    include_directories('..' / 'panel-plugin'),
  ],
  dependencies: [
    glib,
  ],
)

test('output-parser', test_output_parser)

# parse-dump os a developer tool, not a test: see HOWTO
parse_dump = executable(
  'parse-dump',
  [
    'parse-dump.c',
    '..' / 'panel-plugin' / 'output_parser.c',
  ],
  include_directories: [
    include_directories('..' / 'panel-plugin'),
  ],
  dependencies: [
    glib,
  ],
)