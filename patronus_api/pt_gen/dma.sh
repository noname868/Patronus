rm ht60_key.dat
rm ht60_value.dat

# insmod $HOME/software/icsa-hw/deps/dma_ip_drivers/XDMA/linux-kernel/xdma/xdma.ko

# export DMA_DRIVER_DIR=$HOME/software/icsa-hw/deps/dma_ip_drivers/XDMA/linux-kernel/tools
DMA_DRIVER_DIR=$HOME/software/icsa-hw/deps/dma_ip_drivers/XDMA/linux-kernel/tools

#write
sudo ${DMA_DRIVER_DIR}/dma_to_device -d /dev/xdma0_h2c_0 -a 0x210000000 -c 1 -s 268435456 -f ht60_key.dat 
sudo ${DMA_DRIVER_DIR}/dma_to_device -d /dev/xdma0_h2c_0 -a 0x180000000 -c 1 -s 320 -f ht60_value.dat
#sudo ${DMA_DRIVER_DIR}/dma_to_device -d /dev/xdma0_h2c_0 -a 0x210000000 -c 1 -s 16 -f in.dat -w out.dat

# read
sudo ${DMA_DRIVER_DIR}/dma_from_device -d /dev/xdma0_c2h_0 -a 0x100000000  -c 1 -s 512 -f out1.dat

