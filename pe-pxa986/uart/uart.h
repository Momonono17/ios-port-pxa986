/* PXA UART1 (pxa2xx-uart, 16550-style). Addresses from the T110 kernel
 * (arch/arm/mach-mmp/pxa988.c). TO VERIFY ON DEVICE. */
#define UART1_BASE  0xD4017000u
#define UART_RBR_THR (*(volatile unsigned int *)(UART1_BASE + 0x00))
#define UART_LSR     (*(volatile unsigned int *)(UART1_BASE + 0x14))
#define LSR_THRE     (1u << 5)   /* transmit holding register empty */
