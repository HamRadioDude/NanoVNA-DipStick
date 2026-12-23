#!/usr/bin/env python3
"""Check that the two H4 linker scripts still agree where they must.

    check_f303_ld.py [DIR]              (default: NANOVNA_STM32_F303)

The H4 has two layouts: the released two-part image (STM32F303xC.ld) and the
single-part build for a unit whose low flash belongs to a boot selector
(STM32F303xC_single.ld, DT_SINGLE_PART=1). Only the MEMORY map and the rules
about the parts differ. Everything else -- the region aliases, rules.ld, the
.calsave section, the RAM guarantee and the calibration-area checks -- has to
be the same in both, or the single-part build quietly stops matching the one
that gets tested.

Both files mark that shared text:

    /* DT-LD-SHARED begin */ ... /* DT-LD-SHARED end */

This compares those blocks and fails if they differ, so a change to one file
that was meant for both cannot be forgotten.
"""
import os
import re
import sys

MARKED = re.compile(r"/\* DT-LD-SHARED begin \*/\r?\n(.*?)/\* DT-LD-SHARED end \*/", re.S)


def blocks(path):
    with open(path, newline='') as f:
        found = MARKED.findall(f.read())
    if not found:
        sys.exit('check_f303_ld: %s has no DT-LD-SHARED blocks' % path)
    return [b.replace('\r\n', '\n') for b in found]


def main(argv):
    d = argv[1] if len(argv) > 1 else 'NANOVNA_STM32_F303'
    two, one = os.path.join(d, 'STM32F303xC.ld'), os.path.join(d, 'STM32F303xC_single.ld')
    a, b = blocks(two), blocks(one)

    if len(a) != len(b):
        sys.exit('check_f303_ld: %s has %d shared blocks, %s has %d'
                 % (two, len(a), one, len(b)))
    bad = False
    for n, (x, y) in enumerate(zip(a, b), 1):
        if x != y:
            bad = True
            print('PROBLEM: shared block %d differs between the two scripts:' % n)
            import difflib
            for line in difflib.unified_diff(x.splitlines(), y.splitlines(),
                                             two, one, lineterm='', n=2):
                print('  ' + line)
    if bad:
        print('\nThe two H4 linker scripts have drifted. A change inside a DT-LD-SHARED')
        print('block belongs in both files; only the MEMORY map and the part rules differ.')
        sys.exit(1)
    print('The two H4 linker scripts agree: %d shared block(s), %d lines.'
          % (len(a), sum(x.count('\n') for x in a)))


if __name__ == '__main__':
    main(sys.argv)
