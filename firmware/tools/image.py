from elftools.elf.elffile import ELFFile
from pathlib import Path
import sys,struct
p=Path(sys.argv[1])
base=0x08000000
with p.open('rb') as f:
 e=ELFFile(f)
 chunks=[(s['p_paddr']-base,s.data()) for s in e.iter_segments() if s['p_type']=='PT_LOAD' and s['p_filesz']]
 assert all(0<=a<a+len(d)<=524288 for a,d in chunks)
 data=bytearray([255])*max(a+len(d) for a,d in chunks)
 for a,d in chunks:data[a:a+len(d)]=d
 assert struct.unpack_from('<II',data)==(0x20020000,e['e_entry'])
 assert struct.unpack_from('<I',data,56*4)[0]==e.get_section_by_name('.symtab').get_symbol_by_name('alert_irq')[0]['st_value']
p.with_suffix('.bin').write_bytes(data)
def record(a,k,d):
 b=struct.pack('>BHB',len(d),a,k)+d
 return ':'+(b+bytes([-sum(b)%256])).hex().upper()+'\n'
with p.with_suffix('.hex').open('w') as f:
 for i in range(0,len(data),16):
  if i%65536==0:f.write(record(0,4,struct.pack('>H',(base+i)>>16)))
  f.write(record(i%65536,0,data[i:i+16]))
 f.write(record(0,1,b''))
