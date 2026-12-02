
if [ "$1" = "limitado" ]; then
	echo "Disco de testes LIMITADO a 200 IOPS (casos 5 e 6)"
	DISCO="-drive file=sdb.bin,format=raw,index=1,media=disk,throttling.iops-total=200"
else
	echo "Disco de testes SEM limite (casos 1 a 4)"
	DISCO="-drive file=sdb.bin,format=raw,index=1,media=disk"
fi

qemu-system-i386 \
    --kernel output/images/bzImage \
    --hda output/images/rootfs.ext2 \
    --nographic \
    --append "console=ttyS0 root=/dev/sda" \
    $DISCO
    #--hdb sdb.bin \
    # --hdc vm-swap.img

    #--device e1000,netdev=eth0,mac=aa:bb:cc:dd:ee:ff \
    #--netdev tap,id=eth0,script=custom-scripts/qemu-ifup \
