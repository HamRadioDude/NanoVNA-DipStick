# DipStick (GPL v3 or later): runs harness.cpp's functions from two ELF files in an emulator and
# prints every write to the DMA, ADC and clock registers. Usage: run.py old.elf new.elf
import struct, subprocess, sys
from unicorn import *
from unicorn.arm_const import *

PER, RET = 0x40000000, 0x08000100
ADC_CR2 = 0x40012408

def symbols(elf):
    out = subprocess.run(['arm-none-eabi-nm', elf], capture_output=True, text=True, check=True).stdout
    return {l.split()[2]: int(l.split()[0], 16) for l in out.splitlines() if len(l.split()) == 3}

def load(uc, elf):                     # the ELF's loadable parts, each at its own address
    from elftools.elf.elffile import ELFFile
    with open(elf, 'rb') as f:
        for seg in ELFFile(f).iter_segments():
            if seg['p_type'] == 'PT_LOAD' and seg['p_filesz']: uc.mem_write(seg['p_vaddr'], seg.data())

def run(elf, fn, arg=0, preset=()):
    s = symbols(elf)
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    uc.mem_map(0x08000000, 0x40000); uc.mem_map(0x20000000, 0x10000); uc.mem_map(PER, 0x30000)
    load(uc, elf)
    for a, v in preset: uc.mem_write(a, struct.pack('<I', v))
    log, adc = [], s.get('adcBuffer', 0)
    def name(a):                       # addresses of the test's own buffers differ between the two builds
        return a
    def on_write(uc, access, addr, size, value, _):
        v = value & 0xffffffff
        log.append((addr, v))
    uc.hook_add(UC_HOOK_MEM_WRITE, on_write, begin=PER, end=PER + 0x2ffff)
    def on_read(uc, access, addr, size, value, _):         # RSTCAL and CAL clear themselves before the next read
        cr2, = struct.unpack('<I', uc.mem_read(ADC_CR2, 4))
        if cr2 & 0x0c: uc.mem_write(ADC_CR2, struct.pack('<I', cr2 & ~0x0c))
    uc.hook_add(UC_HOOK_MEM_READ, on_read, begin=ADC_CR2, end=ADC_CR2 + 3)
    uc.reg_write(UC_ARM_REG_SP, 0x2000f000); uc.reg_write(UC_ARM_REG_LR, RET | 1); uc.reg_write(UC_ARM_REG_R0, arg)
    uc.emu_start(s[fn] | 1, RET, count=400_000_000)
    if uc.reg_read(UC_ARM_REG_PC) != RET:
        pc = uc.reg_read(UC_ARM_REG_PC)
        near = max((v, k) for k, v in s.items() if v <= pc)[1]
        sys.exit(f'{elf}: {fn} did not return: stopped at {pc:08x} in {near} after writes ' + ' '.join(f'{a:08x}={v:08x}' for a, v in log[-6:]))
    r0 = uc.reg_read(UC_ARM_REG_R0)
    final = {a: struct.unpack('<I', uc.mem_read(a, 4))[0] for a in
             [0x40020000 + o for o in range(0, 0x90, 4)] + [0x40012400 + o for o in range(0, 0x50, 4)] + [0x40021014, 0x40021018]}
    buf = {s.get('adcBuffer'): 'ADCBUF', s.get('pixels'): 'PIXELS'}
    log = [(a, buf.get(v, v)) for a, v in log]
    final = {a: buf.get(v, v) for a, v in final.items()}
    return r0, log, final

def show(v): return v if isinstance(v, str) else f'{v:08x}'
old, new = sys.argv[1:3]
verbose = '-v' in sys.argv
CNDTR1, CNDTR3 = 0x4002000c, 0x40020034
tests = [('t_adc', 1, ()), ('t_adc', 7, ()), ('t_spi', 2048, ()), ('t_spi', 1, ()), ('t_spi2', 600, ()),
         ('t_fin', 0, ((CNDTR3, 0),)), ('t_fin', 0, ((CNDTR3, 5), (0x40020030, 0x2091)))]
tests += [('t_pos', 0, ((CNDTR1, n),)) for n in (1024, 1023, 513, 512, 2, 1)]
bad = 0
for fn, arg, preset in tests:
    a, b = run(old, fn, arg, preset), run(new, fn, arg, preset)
    same_ret, same_log, same_final = a[0] == b[0], a[1] == b[1], a[2] == b[2]
    def adc_ctl(l):                    # what the ADC is told, in order: its control register, repeats of a value dropped
        seq = [v for x, v in l if x == ADC_CR2]
        return [v for i, v in enumerate(seq) if i == 0 or v != seq[i - 1] or v & 1 and i == len(seq) - 1]
    def last_is_enable(l): return not l or l[-1][0] not in (0x40020008, 0x40020030) or bool(l[-1][1] & 1) or fn == 't_fin'
    same_order = adc_ctl(a[1]) == adc_ctl(b[1]) and last_is_enable(a[1]) == last_is_enable(b[1])
    what = f'{fn}({arg})' + (f' with {", ".join(f"{x:08x}={v}" for x, v in preset)}' if preset else '')
    print(f'{what}: returns {a[0]} / {b[0]}; ' + ('all writes the same' if same_log else 'writes differ') + '; ' +
          ('final registers the same' if same_final else 'final registers differ') +
          ('' if same_order else '; THE ADC CONTROL WRITES ARE IN ANOTHER ORDER'))
    if not same_ret or not same_order: bad += 1
    if not same_final:
        bad += 1
        for k in a[2]:
            if a[2][k] != b[2][k]: print(f'    final {k:08x}: mculib {show(a[2][k])}  hal {show(b[2][k])}')
    if verbose or not same_log:
        for tag, l in (('mculib', a[1]), ('hal   ', b[1])):
            print('    ' + tag + ': ' + '  '.join(f'{x:08x}={show(v)}' for x, v in l))
print('RESULT:', 'the same' if not bad else f'{bad} difference(s)')
sys.exit(1 if bad else 0)
