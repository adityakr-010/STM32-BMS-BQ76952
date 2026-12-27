"""Run the actual target setup code with idealized STM32L4 status and time."""
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_MCLASS,UC_MODE_THUMB,UC_HOOK_MEM_WRITE,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_PC,UC_ARM_REG_SP,UC_ARM_REG_LR
from pathlib import Path
import struct,subprocess
def run(image,hse):
    p=Path('build/'+image)
    m=Uc(UC_ARCH_ARM,UC_MODE_MCLASS|UC_MODE_THUMB)
    syms={s[2]:int(s[0],16) for line in subprocess.check_output(['nm',str(p)+'.elf'],text=True).splitlines() if len(s:=line.split())==3}
    for a,n in [(0x08000000,524288),(0x20000000,131072),(0x40000000,0x30000),(0x48000000,0x3000),(0xe0000000,0x10000)]:
        m.mem_map(a,n)
    raw=p.with_suffix('.bin').read_bytes()
    m.mem_write(0x08000000,raw)
    m.reg_write(UC_ARM_REG_SP,0x20020000)
    m.reg_write(UC_ARM_REG_LR,0x08070001)
    def get(a):return int.from_bytes(m.mem_read(a,4),'little')
    def put(a,x):m.mem_write(a,struct.pack('<I',x))
    rcc=0x40021000
    put(rcc,(1<<17 if hse else 0)|1<<10)
    put(rcc+8,(2 if hse else 1)<<2)
    put(0x48000410,0xc0)
    put(0x40006404,1)
    # Skip real elapsed-time delays. Register effects are observed, never injected as test results.
    def skip(u,a,size,ctx):u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    for k in ['delay_ms','usec']:
        a=syms[k]&~1
        m.hook_add(UC_HOOK_CODE,skip,begin=a,end=a)
    m.emu_start(syms['setup'],0x08070000,count=6000000)
    assert m.reg_read(UC_ARM_REG_PC)==0x08070000
    assert get(0x48000404)&0xc0==0xc0 and (get(0x48000400)>>12)&15==5
    assert get(0x40010014)&240==32 and get(0x40010400)&8192
    assert get(0x40003000)==0xcccc
    assert get(0xe000e014)==(7999 if hse else 15999)
    assert bool(get(0x4000641c))==hse
    if hse:
        assert get(0x4000641c)==0x001c0000
        assert (get(0x48000024)>>12)&255==0x99
    print(image,'HSE' if hse else 'HSI fallback','setup register model passed')
for image in ('monitor','bench'):
    for hse in (True,False):run(image,hse)
