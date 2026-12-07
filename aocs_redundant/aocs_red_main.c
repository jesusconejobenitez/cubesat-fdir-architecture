#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

#define UART_RED_PATH "/dev/uart/aocs_red_to_csw"
#define PDU_POWER_LINE "/dev/uart/pdu_aocs_red_power"

void bootloader_aocs_red() {
    printf("[BOOTLOADER AOCS-RED] ENERGY DETECTED.\n");
    printf("[BOOTLOADER AOCS-RED] Verifying checksum CRC 'AOCS_SW_Redundant.bin'...\n");
    usleep(500000);
    printf("[BOOTLOADER AOCS-RED] Checksum CRC32 OK.\n");
    printf("[BOOTLOADER AOCS-RED] AOCS is started.\n");
}

int main() {
    setbuf(stdout, NULL);

    printf("[AOCS-RED STANDBY] System without power. Waiting PDU Signal...\n");

    // Esperar a que la PDU habilite la alimentación física de este procesador
    while (1) {
        int pdu_fd = open(PDU_POWER_LINE, O_RDONLY);
        if (pdu_fd >= 0) {
            char buf[16] = {0};
            read(pdu_fd, buf, sizeof(buf) - 1);
            close(pdu_fd);
            if (strstr(buf, "POWER_ON") != NULL) {
                break; // Energy Received
            }
        }
        usleep(300000);
    }

    // Arranque por software tras recibir energía
    bootloader_aocs_red();

    // Sleep until UART is created by the CSW
    while (access(UART_RED_PATH, F_OK) != 0) {
        sleep(1);
    }

    int uart_fd = open(UART_RED_PATH, O_WRONLY);
    if (uart_fd < 0) {
        perror("Error al abrir puerto UART Redundante");
        exit(EXIT_FAILURE);
    }

    printf("[AOCS-RED SW] Sending Telemetry from Redundant AOCS...\n");

    for (int i = 1; i <= 5; i++) {
        char msg[128];
        snprintf(msg, sizeof(msg), "STAT=REDUNDANT_ACTIVE | RECOVERY_PACKET=%d\n", i);
        write(uart_fd, msg, strlen(msg));
        printf("[AOCS-RED TX] %s", msg);
        sleep(1);
    }

    printf("[AOCS-RED SW] REDUDANT OK.\n");
    close(uart_fd);
    return 0;
}