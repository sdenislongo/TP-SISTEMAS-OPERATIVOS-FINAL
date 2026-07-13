#!/bin/bash
# ==============================================================================
# tp.sh - Script para compilar y levantar el TP "Plug & Pray" (CdeCompila)
#          en la VM Ubuntu Server de la cátedra de SO (UTN FRBA).
#
# Uso:
#   ./tp.sh commons          -> clona e instala so-commons-library (una sola vez por VM)
#   ./tp.sh build [debug|release]  -> compila todos los módulos (default: debug)
#   ./tp.sh clean            -> make clean en todos los módulos
#   ./tp.sh run               -> levanta todos los módulos en una sesión tmux
#   ./tp.sh stop              -> mata la sesión tmux (todos los módulos)
#   ./tp.sh status            -> muestra las ventanas activas de la sesión
#
# Basado en la Guía de despliegue de la cátedra:
#   https://docs.utnso.com.ar/guias/herramientas/deploy
# El método oficial recomendado para desplegar en una VM limpia sigue siendo
# so-deploy (ver README.md del repo). Este script es para uso diario en una
# VM donde el repo ya está clonado, para no repetir los mismos comandos.
# ==============================================================================

set -uo pipefail

# ------------------------------------------------------------------------------
# CONFIGURACIÓN - Editar según lo que necesiten levantar
# ------------------------------------------------------------------------------

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SESSION="tp"

# Path (relativo a SCRIPTS_BASEPATH del kernelMemory.config) del pseudocódigo
# del proceso inicial que arranca kernel_scheduler.
PROCESO_INICIAL="${PROCESO_INICIAL:-PLANI_PRE_0.prc}"

# Cantidad de CPUs a levantar (todas reusan cpu/cpu.config, solo cambia el ID).
CPU_COUNT="${CPU_COUNT:-1}"

# Dispositivos de IO a levantar: "nombre_ventana:TIPO" (TIPO = STDIN | STDOUT | SLEEP)
IO_DEVICES=("stdin:STDIN" "stdout:STDOUT" "sleep:SLEEP")

# Memory sticks a levantar: "nombre_ventana:tamanio_bytes:archivo_config"
# Si levantan más de uno, cada uno necesita su propio config con un
# PUERTO_MEMORY_STICK distinto (memory_stick corre su propio server para las CPUs).
MEMORY_STICKS=("ms1:1024:memory_stick/memoryStick.config")

# Segundos de espera entre levantar un server y el siguiente módulo que se
# conecta a él (para no pegarle a un puerto que todavía no está escuchando).
WAIT_SERVER="${WAIT_SERVER:-2}"

# ------------------------------------------------------------------------------

MODULOS=(utils kernel_memory kernel_scheduler cpu io memory_stick swap)
MODULOS_EJECUTABLES=(kernel_memory kernel_scheduler cpu io memory_stick swap)

log()  { echo -e "\033[1;36m[tp.sh]\033[0m $*"; }
warn() { echo -e "\033[1;33m[tp.sh][AVISO]\033[0m $*"; }
err()  { echo -e "\033[1;31m[tp.sh][ERROR]\033[0m $*" >&2; }

# ------------------------------------------------------------------------------
# commons: clona e instala so-commons-library si no está instalada
# ------------------------------------------------------------------------------
cmd_commons() {
    if ldconfig -p | grep -q "libcommons.so"; then
        log "so-commons-library ya está instalada, no hago nada."
        return 0
    fi

    log "Instalando so-commons-library..."
    local tmp_dir
    tmp_dir="$(mktemp -d)"
    git clone https://github.com/sisoputnfrba/so-commons-library "$tmp_dir" || { err "Fallo el clone de so-commons-library"; exit 1; }
    (cd "$tmp_dir" && make debug && sudo make install) || { err "Fallo la instalación de so-commons-library"; exit 1; }
    rm -rf "$tmp_dir"
    log "so-commons-library instalada."
}

# ------------------------------------------------------------------------------
# build: compila todos los módulos (utils se compila solo como dependencia
# de cada uno, pero lo pisamos primero igual para tener el error más claro)
# ------------------------------------------------------------------------------
cmd_build() {
    local modo="${1:-debug}"
    if [[ "$modo" != "debug" && "$modo" != "release" ]]; then
        err "Modo inválido: $modo (usar 'debug' o 'release')"
        exit 1
    fi

    log "Compilando en modo $modo..."
    for mod in "${MODULOS_EJECUTABLES[@]}"; do
        log "== $mod =="
        make -C "$REPO_ROOT/$mod" "$modo" || { err "Fallo la compilación de $mod"; exit 1; }
    done
    log "Compilación terminada. Binarios en <modulo>/bin/<modulo>"
}

# ------------------------------------------------------------------------------
# clean: make clean en todos los módulos
# ------------------------------------------------------------------------------
cmd_clean() {
    for mod in "${MODULOS[@]}"; do
        make -C "$REPO_ROOT/$mod" clean 2>/dev/null
    done
    log "Limpieza terminada."
}

# ------------------------------------------------------------------------------
# run: levanta todos los módulos en una sesión de tmux, cada uno en su
# propia ventana, respetando el orden servidor -> clientes.
# ------------------------------------------------------------------------------
cmd_run() {
    if tmux has-session -t "$SESSION" 2>/dev/null; then
        warn "Ya hay una sesión '$SESSION' corriendo. Hacé './tp.sh stop' antes de levantar otra."
        exit 1
    fi

    for mod in "${MODULOS_EJECUTABLES[@]}"; do
        if [[ ! -x "$REPO_ROOT/$mod/bin/$mod" ]]; then
            err "No existe $mod/bin/$mod. Corré './tp.sh build' primero."
            exit 1
        fi
    done

    log "Creando sesión tmux '$SESSION'..."
    tmux new-session -d -s "$SESSION" -n "kernel_memory" "cd '$REPO_ROOT/kernel_memory' && ./bin/kernel_memory kernelMemory.config; read -p 'Presioná ENTER para cerrar...'"

    log "Esperando ${WAIT_SERVER}s a que kernel_memory levante su servidor..."
    sleep "$WAIT_SERVER"

    warn "Si kernel_scheduler crashea a kernel_memory apenas se conecta (segfault"
    warn "al crear el proceso inicial), es el bug de framing en CREAR_PROCESO"
    warn "que falta el campo len_path en enviar_proceso_nuevo (procesos.c)."

    tmux new-window -t "$SESSION" -n "kernel_scheduler" "cd '$REPO_ROOT/kernel_scheduler' && ./bin/kernel_scheduler kernelScheduler.config '$PROCESO_INICIAL'; read -p 'Presioná ENTER para cerrar...'"

    log "Esperando ${WAIT_SERVER}s a que kernel_scheduler termine el handshake..."
    sleep "$WAIT_SERVER"

    for entry in "${MEMORY_STICKS[@]}"; do
        IFS=':' read -r nombre tamanio config <<< "$entry"
        tmux new-window -t "$SESSION" -n "$nombre" "cd '$REPO_ROOT/memory_stick' && ./bin/memory_stick '$config' '$tamanio'; read -p 'Presioná ENTER para cerrar...'"
    done

    tmux new-window -t "$SESSION" -n "swap" "cd '$REPO_ROOT/swap' && ./bin/swap swap.config; read -p 'Presioná ENTER para cerrar...'"

    log "Esperando ${WAIT_SERVER}s a que memory_stick levante su servidor para CPUs..."
    sleep "$WAIT_SERVER"

    for ((i = 1; i <= CPU_COUNT; i++)); do
        tmux new-window -t "$SESSION" -n "cpu$i" "cd '$REPO_ROOT/cpu' && ./bin/cpu cpu.config $i; read -p 'Presioná ENTER para cerrar...'"
    done

    for entry in "${IO_DEVICES[@]}"; do
        IFS=':' read -r nombre tipo <<< "$entry"
        tmux new-window -t "$SESSION" -n "io_$nombre" "cd '$REPO_ROOT/io' && ./bin/io io.config '$tipo'; read -p 'Presioná ENTER para cerrar...'"
    done

    log "Todo levantado. Para ver los módulos: tmux attach -t $SESSION"
    log "Ctrl+B luego un número cambia de ventana. Ctrl+B luego D te saca sin matar nada."
}

# ------------------------------------------------------------------------------
# stop: mata la sesión tmux completa (todos los procesos del TP)
# ------------------------------------------------------------------------------
cmd_stop() {
    if tmux has-session -t "$SESSION" 2>/dev/null; then
        tmux kill-session -t "$SESSION"
        log "Sesión '$SESSION' terminada."
    else
        warn "No hay ninguna sesión '$SESSION' corriendo."
    fi
}

cmd_status() {
    if tmux has-session -t "$SESSION" 2>/dev/null; then
        tmux list-windows -t "$SESSION"
    else
        warn "No hay ninguna sesión '$SESSION' corriendo."
    fi
}

# ------------------------------------------------------------------------------

case "${1:-}" in
    commons) cmd_commons ;;
    build)   cmd_build "${2:-debug}" ;;
    clean)   cmd_clean ;;
    run)     cmd_run ;;
    stop)    cmd_stop ;;
    status)  cmd_status ;;
    *)
        echo "Uso: $0 {commons|build [debug|release]|clean|run|stop|status}"
        exit 1
        ;;
esac
