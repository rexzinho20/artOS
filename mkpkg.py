# gera pacotes.img: cada .sh e um script, cada .c vira um programa
import glob, os, struct, subprocess
pk=[]
for f in sorted(glob.glob('pacotes/*.sh')+glob.glob('pacotes/*.c')):
    name,ext=os.path.splitext(os.path.basename(f))
    if ext=='.sh':
        data=open(f,'rb').read()
    else:
        subprocess.check_call(
            'gcc -m32 -march=i386 -Os -ffreestanding -fno-pic -fno-pie '
            '-fno-stack-protector -fno-builtin -fno-asynchronous-unwind-tables '
            '-mgeneral-regs-only -c %s -o app.o && '
            'ld -m elf_i386 -T app.ld app.o -o app.elf && '
            'objcopy -O binary app.elf app.bin' % f,
            shell=True
        )
        data=b'APP1'+open('app.bin','rb').read()
    assert len(data)<=2000 and len(name)<16 and len(pk)<20,f
    pk.append((name,data))
img=bytearray(1474560); lba=1
img[:8]=b'APKG'+struct.pack('<I',len(pk))
for i,(n,d) in enumerate(pk):
    img[8+i*24:32+i*24]=struct.pack('<16sII',n.encode(),lba,len(d))
    img[lba*512:lba*512+len(d)]=d
    lba+=(len(d)+511)//512
open('pacotes.img','wb').write(img)
print([(n,len(d)) for n,d in pk])
