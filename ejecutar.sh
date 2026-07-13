#!/bin/bash

xterm -hold -e "./kernel_memory/bin/kernel_memory ./kernel_memory/kernelMemory.config" &
sleep 1

xterm -hold -e "./kernel_scheduler/bin/kernel_scheduler ./kernel_scheduler/kernelScheduler.config PLANI_PRE_1.prc" &
sleep 1

xterm -hold -e "./swap/bin/swap ./swap/swap.config" &
sleep 1

xterm -hold -e "./io/bin/io ./io/io.config SLEEP" &
sleep 1

xterm -hold -e "./cpu/bin/cpu ./cpu/cpu.config 1" &