#!/bin/bash

xterm -hold -e "./kernel_memory/bin/kernel_memory ./kernel_memory/KMBasePHP.config" &
sleep 1

xterm -hold -e "./kernel_scheduler/bin/kernel_scheduler ./kernel_scheduler/KSBase.config ES3_1.prc" &
sleep 1

xterm -hold -e "./swap/bin/swap ./swap/swap.config" &
sleep 1

xterm -hold -e "./memory_stick/bin/memory_stick ./memory_stick/MS1.config 256" &
sleep 1
xterm -hold -e "./memory_stick/bin/memory_stick ./memory_stick/MS1.config 256" &
sleep 1


xterm -hold -e "./io/bin/io ./io/io.config STDIN" &
sleep 1
xterm -hold -e "./io/bin/io ./io/io.config STDOUT" &
sleep 1
xterm -hold -e "./io/bin/io ./io/io.config SLEEP" &
sleep 1

xterm -hold -e "./cpu/bin/cpu ./cpu/cpu.config 67" &
sleep 1