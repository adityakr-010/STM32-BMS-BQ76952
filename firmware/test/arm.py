"""Run the exact Thumb images from the reset vector with simulated port calls."""
import struct
from pathlib import Path
import subprocess
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_SP

def check(name, fault):
    raw = Path('build/'+name+'.bin').read_bytes()
    elf = 'build/'+name+'.elf'
    sym = {entry[2]:int(entry[0],16) for line in subprocess.check_output(['nm',elf],text=True).splitlines() if len(entry:=line.split())==3}
    sp, entry = struct.unpack_from('<II',raw)
    assert sp==0x20020000 and entry==sym['_start']==struct.unpack_from('<I',Path(elf).read_bytes(),24)[0]
    cpu=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
    cpu.mem_map(0x08000000,512*1024)
    cpu.mem_write(0x08000000,raw)
    cpu.mem_map(0x20000000,128*1024)
    cpu.reg_write(UC_ARM_REG_SP,sp)
    cpu.mem_write(sym['mhz'],struct.pack('<I',8))
    dm=bytearray(65536)
    regs=bytearray(256)
    def w16(a,r,v):
        struct.pack_into('<H',a,r,v&65535)
    w16(dm,1,0x7695)
    for r in [0x14,0x16,0x18,0x32]:w16(regs,r,3950)
    for r in [0x70,0x74,0x76]:w16(regs,r,2982)
    w16(regs,0x34,1580)
    now=0
    staged=b''
    sent=0
    frames=[]
    stream=bytearray()
    held=False
    stop_time=None
    def port(u,addr,size,fn):
        nonlocal now,staged,sent,held,stop_time
        a,b,n=[u.reg_read(reg) for reg in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2)]
        ret=1
        if fn=='setup':u.mem_write(sym['mhz'],struct.pack('<I',8))
        elif fn=='idle':
            now+=2
            if now>=4700 and not held:
                held=True
                u.mem_write(sym['service'],struct.pack('<I',0x42454e43))
            if fault!='timeout' or now<5900:
                u.mem_write(sym['heartbeat'],struct.pack('<I',now//100))
            if now>=6200 and fault=='stop':
                u.mem_write(sym['service'],struct.pack('<I',0x53544f50))
        elif fn=='delay_ms':now+=a
        elif fn=='ms':ret=now
        elif fn=='alert':ret=0
        elif fn=='tx':stream.append(a&255)
        elif fn=='can':frames.append((now,a,struct.unpack('<4H',u.mem_read(b,8))))
        elif fn=='wr':
            data=u.mem_read(b,n)
            if a==0x3e:
                staged=data
                cmd=int.from_bytes(data,'little')
                if cmd==0x90:regs[18]=1
                elif cmd==0x92:regs[18]=0
                elif cmd==0x22:dm[0x57]^=16
                elif cmd==0x96:
                    assert dm[0x57]&16 and now>=4700 and name=='bench'
                    regs[127]=5
                    sent+=1
                elif cmd==0x95:
                    if now>=6200 and not stop_time:stop_time=now
                    regs[127]=0
            elif a==0x60:
                assert (sum(staged)+data[0])%256==255 and data[1]==len(staged)+2
                i=int.from_bytes(staged[:2],'little')
                dm[i:i+len(staged)-2]=staged[2:]
            elif a==0x62:regs[a]=0
            else:raise AssertionError(a)
        elif fn=='rd':
            if now>=6200:
                if fault=='ocd':w16(regs,0x3a,-5001)
                if fault=='occ':w16(regs,0x3a,1001)
                if fault=='ov':w16(regs,0x32,4260)
                if fault=='io' and a==0x34:ret=0
                if fault=='reset':regs[18]=8
                if fault=='hot':w16(regs,0x76,3250)
                if fault=='uv':w16(regs,0x14,2900)
                if fault=='pf':regs[11]=4
                if fault=='stale':regs[0x62]=0
            if a==0x62 and not (fault=='stale' and now>=6200):regs[0x62]=128
            if a==0x3e:data=staged[:2]
            elif a==0x40:
                i=int.from_bytes(staged[:2],'little')
                data=dm[i:i+n]
            else:data=regs[a:a+n]
            u.mem_write(b,bytes(data))
        if now>=7600:
            u.emu_stop()
            return
        u.reg_write(UC_ARM_REG_R0,ret&0xffffffff)
        u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    for fn in 'setup idle restore save ms delay_ms led alert can kick tx rd wr'.split():
        if fn in sym:
            a=sym[fn]&~1
            cpu.hook_add(UC_HOOK_CODE,port,fn,begin=a,end=a)
    cpu.emu_start(entry,0,count=4000000)
    assert now>=7600, (now,hex(cpu.reg_read(UC_ARM_REG_PC)))
    states=[m for _,i,m in frames if i==0x513]
    assert any(m[0]==1 for m in states), states
    assert (sent>0)==(name=='bench')
    mask={'ov':64,'uv':32,'io':1,'hot':128,'stop':8192,'reset':2,'stale':4,'pf':8,'timeout':8192,'ocd':512,'occ':256}[fault]
    assert states[-1][0]==3 and states[-1][1]&mask and not regs[127] and stop_time,states
    assert len(set(i for _,i,_ in frames))==10
    assert all(m[2]==4900 and m[3]==int(name=='bench') for _,i,m in frames if i==0x517)
    assert all(max(m[1:3])<=5000 for _,i,m in frames if i==0x514)
    assert b'ms,state' in stream
    print(name,fault,'OK, modeled off request after',stop_time-6200,'ms')
for image in ['monitor','bench']:
    for why in ['ov','uv','io','hot','stop','reset','stale','pf','occ','ocd']+(['timeout'] if image=='bench' else []):
        check(image,why)
