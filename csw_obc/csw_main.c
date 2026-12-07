#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/select.h>
#include <errno.h>

#define UART_PRI_PATH "/dev/uart/aocs_pri_to_csw"
#define UART_RED_PATH "/dev/uart/aocs_red_to_csw"
#define PDU_POWER_LINE "/dev/uart/pdu_aocs_red_power"

void purge_old_state_files() {
    unlink(PDU_POWER_LINE);
    unlink(UART_PRI_PATH);
    unlink(UART_RED_PATH);
}

// --- LÓGICA DEL BOOTLOADER ESPACIAL (ECSS-E-ST-40C) ---
typedef struct {
    int reset_count;
    int last_boot_status;
} NVRAM_Table;

int verify_crc32(const char* image_name, int simulate_corruption) {
    printf("[BOOTLOADER CSW] Verifying checksum CRC of '%s'...\n", image_name);
    usleep(500000);
    if (simulate_corruption) {
        printf("[BOOTLOADER CSW] ERROR: Checksum CRC mismatch in '%s'!\n", image_name);
        return 0;
    }
    printf("[BOOTLOADER CSW] OK: Integrity Check of '%s' OK.\n", image_name);
    return 1;
}

void bootloader_csw_entry() {
    printf("====================================================\n");
    printf("[BOOTLOADER CSW] STARTED.\n");
    
    // Simulación de lectura de NVRAM (Non-Volatile RAM)
    NVRAM_Table nvram = { .reset_count = 1, .last_boot_status = 0 };
    //printf("[BOOTLOADER CSW] NVRAM: Reinicios acumulados = %d\n", nvram.reset_count);

    int crc_nominal_corrupted = 0; // Cambiar a 1 para probar fallo de SW en arranque nominal

    if (!crc_nominal_corrupted && nvram.reset_count < 3) {
        if (verify_crc32("CSW_Nominal.bin", 0)) {
            printf("[BOOTLOADER CSW] Executing -> CSW_Nominal.bin\n");
        }
    } else {
        printf("[BOOTLOADER CSW] FDIR WARNING: Checksum failed. Checking backup system image...\n");
        verify_crc32("CSW_Golden_Image.bin", 0);
        printf("[BOOTLOADER CSW] Executing -> CSW_Golden_Image.bin\n");
    }
    printf("[CSW ACTIVE] Systems Operative OK.\n");
    printf("====================================================\n\n");
}

// --- LÓGICA DE SUPERVISIÓN UART Y FDIR ---
void create_fifo_if_not_exists(const char* path) {
    if (mkfifo(path, 0666) < 0 && errno != EEXIST) {
        perror("Error al crear FIFO");
    }
}

void activate_cold_redundancy_pdu() {
    printf("[CSW FDIR ALARM] AOCS PRIMARY NOT RESPONDING.\n");
    printf("[CSW FDIR ACTION 1/3] Cutting power to AOCS Primary...\n");
    printf("[CSW FDIR ACTION 2/3] Activating relay PDU AOCS Redundant...\n");
    
    // Crear el archivo de señal que simula el interruptor físico de corriente de la PDU
    int pdu_fd = open(PDU_POWER_LINE, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (pdu_fd >= 0) {
        write(pdu_fd, "POWER_ON", 8);
        close(pdu_fd);
    }
    printf("[CSW FDIR ACTION 3/3] Changing UART to second channel (/dev/uart/aocs_red_to_csw).\n");
}

int monitor_uart_channel(int uart_fd, const char* channel_name, int max_timeouts) {
    int missed_heartbeats = 0;
    char buffer[256];

    while (missed_heartbeats < max_timeouts) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(uart_fd, &readfds);

        struct timeval tv = { .tv_sec = 1, .tv_usec = 500000 };
        int rv = select(uart_fd + 1, &readfds, NULL, NULL, &tv);

        if (rv > 0 && FD_ISSET(uart_fd, &readfds)) {
            ssize_t bytes_read = read(uart_fd, buffer, sizeof(buffer) - 1);
            if (bytes_read > 0) {
                buffer[bytes_read] = '\0';
                printf("[CSW RX %s] Telemetry: %s", channel_name, buffer);
                missed_heartbeats = 0;
            } else {
                missed_heartbeats++;
                printf("[CSW FDIR WARN] %s NO DATA (%d/%d)\n", channel_name, missed_heartbeats, max_timeouts);
            }
        } else {
            missed_heartbeats++;
            printf("[CSW FDIR WARN] %s TIMEOUT (%d/%d)\n", channel_name, missed_heartbeats, max_timeouts);
        }
    }
    return 0; // Canal caído
}

int main() {
    setbuf(stdout, NULL);

    purge_old_state_files();

    bootloader_csw_entry();

    create_fifo_if_not_exists(UART_PRI_PATH);
    create_fifo_if_not_exists(UART_RED_PATH);

    printf("[CSW FDIR] Listening UART BUS AOCS Primary...\n");
    int uart_pri_fd = open(UART_PRI_PATH, O_RDONLY | O_NONBLOCK);
    
    // Monitorizar AOCS Primary hasta que caiga
    monitor_uart_channel(uart_pri_fd, "AOCS_PRI", 3);
    close(uart_pri_fd);

    // Ejecutar protocolo de recuperación FDIR
    activate_cold_redundancy_pdu();

    // Abrir y monitorizar canal de AOCS Redundant
    int uart_red_fd = open(UART_RED_PATH, O_RDONLY | O_NONBLOCK);
    printf("[CSW FDIR] Waiting system restart from AOCS Redundant...\n");
    monitor_uart_channel(uart_red_fd, "AOCS_RED", 10);
    close(uart_red_fd);

    return 0;
}