/*
 * DipStick for the NanoVNA V2: the USB port as a serial port (CDC ACM). See usb_serial.hpp.
 * Written for DipStick on libopencm3's USB device stack. GPL v3 or later.
 */
#include "usb_serial.hpp"
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/cm3/nvic.h>
#include <libopencm3/usb/usbd.h>
#include <libopencm3/usb/cdc.h>
#include <libopencm3/stm32/st_usbfs.h>

namespace {

enum : uint8_t { EP_OUT = 0x01, EP_IN = 0x82, EP_NOTIFY = 0x83 };
constexpr uint16_t PACKET = 64;

/* The identity the NanoVNA V2 has always had, which PC programs look for */
const usb_device_descriptor device_desc = {
	.bLength = USB_DT_DEVICE_SIZE,
	.bDescriptorType = USB_DT_DEVICE,
	.bcdUSB = 0x0200,
	.bDeviceClass = USB_CLASS_CDC,
	.bDeviceSubClass = 0,
	.bDeviceProtocol = 0,
	.bMaxPacketSize0 = 64,
	.idVendor = 0x04b4,
	.idProduct = 0x0008,
	.bcdDevice = 0x0001,
	.iManufacturer = 1,
	.iProduct = 2,
	.iSerialNumber = 3,
	.bNumConfigurations = 1,
};

/* Interface 0: the control side (line settings, which are accepted and ignored) */
const usb_endpoint_descriptor notify_ep[] = {{
	.bLength = USB_DT_ENDPOINT_SIZE,
	.bDescriptorType = USB_DT_ENDPOINT,
	.bEndpointAddress = EP_NOTIFY,
	.bmAttributes = USB_ENDPOINT_ATTR_INTERRUPT,
	.wMaxPacketSize = 16,
	.bInterval = 255,
	.extra = nullptr,
	.extralen = 0,
}};

struct __attribute__((packed)) cdc_functions {
	usb_cdc_header_descriptor header;
	usb_cdc_call_management_descriptor call_mgmt;
	usb_cdc_acm_descriptor acm;
	usb_cdc_union_descriptor cdc_union;
};
const cdc_functions functions = {
	.header = {
		.bFunctionLength = sizeof(usb_cdc_header_descriptor),
		.bDescriptorType = CS_INTERFACE,
		.bDescriptorSubtype = USB_CDC_TYPE_HEADER,
		.bcdCDC = 0x0110,
	},
	.call_mgmt = {
		.bFunctionLength = sizeof(usb_cdc_call_management_descriptor),
		.bDescriptorType = CS_INTERFACE,
		.bDescriptorSubtype = USB_CDC_TYPE_CALL_MANAGEMENT,
		.bmCapabilities = 0,
		.bDataInterface = 1,
	},
	.acm = {
		.bFunctionLength = sizeof(usb_cdc_acm_descriptor),
		.bDescriptorType = CS_INTERFACE,
		.bDescriptorSubtype = USB_CDC_TYPE_ACM,
		.bmCapabilities = 0,
	},
	.cdc_union = {
		.bFunctionLength = sizeof(usb_cdc_union_descriptor),
		.bDescriptorType = CS_INTERFACE,
		.bDescriptorSubtype = USB_CDC_TYPE_UNION,
		.bControlInterface = 0,
		.bSubordinateInterface0 = 1,
	},
};
const usb_interface_descriptor control_if[] = {{
	.bLength = USB_DT_INTERFACE_SIZE,
	.bDescriptorType = USB_DT_INTERFACE,
	.bInterfaceNumber = 0,
	.bAlternateSetting = 0,
	.bNumEndpoints = 1,
	.bInterfaceClass = USB_CLASS_CDC,
	.bInterfaceSubClass = USB_CDC_SUBCLASS_ACM,
	.bInterfaceProtocol = USB_CDC_PROTOCOL_AT,
	.iInterface = 0,
	.endpoint = notify_ep,
	.extra = &functions,
	.extralen = sizeof(functions),
}};

/* Interface 1: the data, one bulk endpoint each way */
const usb_endpoint_descriptor data_eps[] = {{
	.bLength = USB_DT_ENDPOINT_SIZE,
	.bDescriptorType = USB_DT_ENDPOINT,
	.bEndpointAddress = EP_OUT,
	.bmAttributes = USB_ENDPOINT_ATTR_BULK,
	.wMaxPacketSize = PACKET,
	.bInterval = 1,
	.extra = nullptr,
	.extralen = 0,
}, {
	.bLength = USB_DT_ENDPOINT_SIZE,
	.bDescriptorType = USB_DT_ENDPOINT,
	.bEndpointAddress = EP_IN,
	.bmAttributes = USB_ENDPOINT_ATTR_BULK,
	.wMaxPacketSize = PACKET,
	.bInterval = 1,
	.extra = nullptr,
	.extralen = 0,
}};
const usb_interface_descriptor data_if[] = {{
	.bLength = USB_DT_INTERFACE_SIZE,
	.bDescriptorType = USB_DT_INTERFACE,
	.bInterfaceNumber = 1,
	.bAlternateSetting = 0,
	.bNumEndpoints = 2,
	.bInterfaceClass = USB_CLASS_DATA,
	.bInterfaceSubClass = 0,
	.bInterfaceProtocol = 0,
	.iInterface = 0,
	.endpoint = data_eps,
	.extra = nullptr,
	.extralen = 0,
}};

const usb_interface interfaces[] = {
	{ .cur_altsetting = nullptr, .num_altsetting = 1, .iface_assoc = nullptr, .altsetting = control_if },
	{ .cur_altsetting = nullptr, .num_altsetting = 1, .iface_assoc = nullptr, .altsetting = data_if },
};

const usb_config_descriptor config_desc = {
	.bLength = USB_DT_CONFIGURATION_SIZE,
	.bDescriptorType = USB_DT_CONFIGURATION,
	.wTotalLength = 0,                 /* filled in by libopencm3 */
	.bNumInterfaces = 2,
	.bConfigurationValue = 1,
	.iConfiguration = 0,
	.bmAttributes = 0x80,              /* bus powered */
	.bMaxPower = 0x32,                 /* 100 mA */
	.interface = interfaces,
};

/* The same strings the NanoVNA V2's firmware has always reported, in case a program checks them */
const char *const strings[] = {
	"Black Sphere Technologies",
	"CDC-ACM Demo",
	"DEMO",
};

uint8_t control_buffer[128];
usbd_device *dev;
USBSerial::ReceiveFn on_receive;

/* Class requests: line state and line coding are accepted; nothing depends on them */
usbd_request_return_codes control_request(usbd_device *, usb_setup_data *req, uint8_t **, uint16_t *len,
                                          usbd_control_complete_callback *) {
	if (req->bRequest == USB_CDC_REQ_SET_CONTROL_LINE_STATE)
		return USBD_REQ_HANDLED;
	if (req->bRequest == USB_CDC_REQ_SET_LINE_CODING)
		return *len < sizeof(usb_cdc_line_coding) ? USBD_REQ_NOTSUPP : USBD_REQ_HANDLED;
	return USBD_REQ_NOTSUPP;
}

void data_received(usbd_device *d, uint8_t) {
	char buf[PACKET];
	int len = usbd_ep_read_packet(d, EP_OUT, buf, PACKET);
	if (on_receive && len > 0) on_receive(reinterpret_cast<uint8_t *>(buf), len);
}

void set_config(usbd_device *d, uint16_t) {
	usbd_ep_setup(d, EP_OUT, USB_ENDPOINT_ATTR_BULK, PACKET, data_received);
	usbd_ep_setup(d, EP_IN, USB_ENDPOINT_ATTR_BULK, PACKET, nullptr);
	usbd_ep_setup(d, EP_NOTIFY, USB_ENDPOINT_ATTR_INTERRUPT, 16, nullptr);
	usbd_register_control_callback(d, USB_REQ_TYPE_CLASS | USB_REQ_TYPE_INTERFACE,
	                               USB_REQ_TYPE_TYPE | USB_REQ_TYPE_RECIPIENT, control_request);
}

void serve() {
	if (dev) usbd_poll(dev);
	*USB_ISTR_REG = 0;
}

} // namespace

void USBSerial::begin(int) {
	rcc_periph_clock_enable(RCC_GPIOA);
	dev = usbd_init(&st_usbfs_v1_usb_driver, &device_desc, &config_desc, strings, 3,
	                control_buffer, sizeof(control_buffer));
	usbd_register_set_config_callback(dev, set_config);
	/* The same interrupt sources the V2 firmware has always used */
	*USB_CNTR_REG |= USB_CNTR_CTRM | USB_CNTR_PMAOVRM | USB_CNTR_ERRM | USB_CNTR_WKUPM |
	                 USB_CNTR_SUSPM | USB_CNTR_RESETM | USB_CNTR_SOFM | USB_CNTR_ESOFM;
	nvic_enable_irq(NVIC_USB_HP_CAN_TX_IRQ);
	nvic_enable_irq(NVIC_USB_LP_CAN_RX0_IRQ);
}

void USBSerial::setReceiveCallback(ReceiveFn fn) { on_receive = fn; }

bool USBSerial::trySend(const char *s, int len) {
	return usbd_ep_write_packet(dev, EP_IN, s, (uint16_t)len) != 0;
}

void USBSerial::print(const char *s, int len) {
	/* 32 bytes a packet, as the V2 firmware has always sent them */
	for (int i = 0; i < len; i += 32) {
		int n = len - i < 32 ? len - i : 32;
		while (usbd_ep_write_packet(dev, EP_IN, s + i, (uint16_t)n) == 0)
			for (int k = 0; k < 1000; k++) __asm__ volatile ("nop");
	}
}

void USBSerial::print(int64_t v) {
	char b[21], *p = b + sizeof b;
	uint64_t u = v < 0 ? 0 - (uint64_t)v : (uint64_t)v;
	*--p = 0;
	do { *--p = (char)('0' + u % 10); u /= 10; } while (u);
	if (v < 0) *--p = '-';
	print(p);
}

extern "C" void usb_hp_can_tx_isr(void) { serve(); }
extern "C" void usb_lp_can_rx0_isr(void) { serve(); }
