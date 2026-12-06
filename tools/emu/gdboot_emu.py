import sys,struct
from unicorn import *
from unicorn.arm_const import *
img=open(sys.argv[1],'rb').read()
# android boot img: header 1632 -> kernel at page 2048
ksize,kaddr=struct.unpack('<II',img[8:16])
kern=img[2048:2048+ksize]
mu=Uc(UC_ARCH_ARM,UC_MODE_ARM)
mu.mem_map(0x10000000,0x30000000)   # 0x10000000..0x40000000 DRAM
mu.mem_write(kaddr,kern)
fbw={}
def hook_w(uc,access,addr,size,val,ud):
    if 0x17000000<=addr<0x17300000: fbw[addr]=val
mu.hook_add(UC_HOOK_MEM_WRITE,hook_w)
mu.mem_map(0x0,0x10000000) if False else None
# UART1 region
mu.mem_map(0xD4017000,0x1000); mu.mem_write(0xD4017014,b"\x20\x00\x00\x00")
mu.reg_write(UC_ARM_REG_R0,0); mu.reg_write(UC_ARM_REG_R1,0xFFFFFFFF); mu.reg_write(UC_ARM_REG_R2,0x10000100)
cnt=[0]
last=[0]
def hc(uc,addr,size,ud):
    cnt[0]+=1; last[0]=addr
mu.hook_add(UC_HOOK_CODE,hc)
try:
    mu.emu_start(kaddr,0,count=int(sys.argv[2]) if len(sys.argv)>2 else 400_000_000)
except UcError as e:
    print("ERR",e,hex(last[0]),"pc",hex(mu.reg_read(UC_ARM_REG_PC)))
print("insns",cnt[0],"last pc",hex(last[0]))
# which bars lit
bars=set()
for a,v in fbw.items():
    o=(a-0x17000000)//4; y,x=divmod(o,1024)
    if 40<=y<56 and v==0x0000FF00: bars.add(x//40)
print("bars",sorted(bars))
import struct as st
t=0x20733000
print("tree hdr",st.unpack('<II',bytes(mu.mem_read(t,8))), bytes(mu.mem_read(t+8,32)).rstrip(b'\0'))
rd=bytes(mu.mem_read(0x20733000+0x1000,16)); print("rd?",rd.hex())
d=bytes(mu.mem_read(0x20733000,5000)); i=d.find(b'RAMDisk'); print("RAMDisk prop",st.unpack('<III',d[i+32:i+44]) if i>0 else None)
