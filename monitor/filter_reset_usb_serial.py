import fcntl
import fnmatch
import os
import time

from platformio.public import DeviceMonitorFilterBase
from serial.tools import list_ports

CP2102 = (0x10C4, 0xEA60)
CP2102_OPEN_PORTS = "/sys/module/cp210x/refcnt"
USBDEVFS_RESET = 0x5514
REAPPEAR_SECONDS = 5


def any_port_open():
    with open(CP2102_OPEN_PORTS) as count:
        return int(count.read()) > 0


def usb_node(port):
    with open(os.path.join(port.usb_device_path, "busnum")) as bus, open(os.path.join(port.usb_device_path, "devnum")) as device:
        return "/dev/bus/usb/%03d/%03d" % (int(bus.read()), int(device.read()))


def reset(port):
    node = usb_node(port)
    if not os.access(node, os.W_OK):
        print(f"--- {port.device} not reset: no write access to {node}")
        return
    with open(node, "wb") as usb:
        fcntl.ioctl(usb, USBDEVFS_RESET)
    deadline = time.monotonic() + REAPPEAR_SECONDS
    while not os.access(port.device, os.R_OK | os.W_OK) and time.monotonic() < deadline:
        time.sleep(0.05)


class ResetUsbSerial(DeviceMonitorFilterBase):
    NAME = "reset_usb_serial"

    def __init__(self, options=None):
        super().__init__(options)
        wanted = self.options.get("port") or "*"
        for port in list_ports.comports():
            if (port.vid, port.pid) == CP2102 and fnmatch.fnmatch(port.device, wanted) and not any_port_open():
                reset(port)
