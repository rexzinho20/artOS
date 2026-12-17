# artOS 0.1

Micro sistema i386 com shell, sistema de arquivos em disquete, mini compilador C e pacotes.

## Construir

```sh
sh build.sh
```

Dependencias: GCC multilib i386, NASM e binutils.

## Executar

```sh
qemu-system-i386 -drive file=artos.img,format=raw,if=floppy -boot a
```

Para gravar em um disquete real no Linux, confira o dispositivo antes:

```sh
sudo dd if=artos.img of=/dev/fd0 bs=512
```
Código-fonte do artOS
