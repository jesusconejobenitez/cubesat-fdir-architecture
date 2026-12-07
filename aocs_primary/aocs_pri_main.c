#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

#define UART_PRI_PATH "/dev/uart/aocs_pri_to_csw"

void bootloader_aocs_pri() {
    printf("[BOOTLOADER AOCS-PRI] Starting AOCS...\n");
    printf("[BOOTLOADER AOCS-PRI] Verifying CRC of 'AOCS_SW_Primary.bin'... OK.\n");
    printf("[BOOTLOADER AOCS-PRI] Booting AOCS Control System Nominal.\n");
}

int main() {
    setbuf(stdout, NULL);

    bootloader_aocs_pri();

    while (access(UART_PRI_PATH, F_OK) != 0) {
        sleep(1);
    }

    int uart_fd = open(UART_PRI_PATH, O_WRONLY);
    if (uart_fd < 0) {
        perror("Error al abrir UART TX");
        exit(EXIT_FAILURE);
    }

    printf("[AOCS-PRI SW] DONE. Sending Telemetry...\n");

    for (int i = 1; i <= 5; i++) {
        char msg[128];
        snprintf(msg, sizeof(msg), "STAT=PRIMARY_OK | PACKET=%d\n", i);
        write(uart_fd, msg, strlen(msg));
        printf("[AOCS-PRI TX] %s", msg);
        sleep(1);
    }

    printf("\n[AOCS-PRI CRASH] *** CRASH // FAILURE ***\n\n");
    close(uart_fd);
    exit(1);
}