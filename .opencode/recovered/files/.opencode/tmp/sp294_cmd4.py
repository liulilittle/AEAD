#!/usr/bin/env python3
# SP294: both commands are real -> the docs/guide/ omission is harmless today.
# But it is a latent defect: a WRONG command in docs/guide/ would not be
# caught.  Fix: documented_files() must scan all docs .md files recursively.
# Also check: does the gate's strip_comments remove '#' lines that are
# legitimate shell comments in a documented command block?  A documented
# command with a '#' comment line would be stripped -> the command after it
# still parsed.  OK.
#
# Also check known_targets(): a Makefiles tree has no build.ninja.  The
# fallback is found=False -> FAIL.  Is there a Makefiles tree configured?
import os
ROOT = '/mnt/f/AEAD'
print('build.ninja exists:', os.path.isfile(os.path.join(ROOT, 'build/wsl-release-native/build.ninja')))
print('Makefile exists:', os.path.isfile(os.path.join(ROOT, 'build/wsl-release-native/Makefile')))

