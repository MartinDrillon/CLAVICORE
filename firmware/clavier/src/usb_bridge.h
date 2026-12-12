#ifndef USB_BRIDGE_H
#define USB_BRIDGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ADR-0033 : transport TinyUSB Raw HID (interface ITF_NUM_HID). Les callbacks
// TinyUSB alimentent un anneau RX non bloquant ; la file TX est vidée par
// usb_bridge_task() depuis la boucle principale. Aucune attente bloquante.

void usb_bridge_init(void);
void usb_bridge_task(void);

// Vrai si le périphérique composite est monté (tud_mounted()).
bool usb_bridge_mounted(void);

// Met une trame de 64 octets en file TX. Retourne false si la file est pleine,
// si `length` dépasse 64 octets ou si `report` est NULL (jamais de blocage).
bool usb_bridge_send_report(const uint8_t *report, size_t length);

// Dépile au plus `max_reports` trames de 64 octets dans `reports`, qui doit
// pointer vers max_reports * 64 octets. Retourne le nombre dépilé.
uint8_t usb_bridge_receive(uint8_t *reports, uint8_t max_reports);

// Vide les files RX et TX (déconnexion USB : aucune trame périmée).
void usb_bridge_reset(void);

#endif
