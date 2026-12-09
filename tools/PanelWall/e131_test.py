"""Send a moving line across two side-by-side GyverPanelWiFi panels."""
import argparse
import socket
import struct
import time
import uuid

PIXELS_PER_UNIVERSE = 170
PORT = 5568


def packet(universe, sequence, cid, rgb):
    # Match the firmware's fixed 638-byte E1.31 packet and pad unused DMX slots.
    data = bytearray(638)
    struct.pack_into('!HH12sHI16s', data, 0, 16, 0, b'ASC-E1.17\0\0\0',
                     0x726E, 4, cid)
    struct.pack_into('!HI64sBHBBH', data, 38, 0x7258, 2, b'GyverPanel Wall Test',
                     100, 0, sequence, 0, universe)
    struct.pack_into('!HBBHHH', data, 115, 0x720B, 2, 0xA1, 0, 1, 513)
    data[126:126 + len(rgb)] = rgb
    return data


def panel_frame(x_offset, width, height, total_width, step):
    rgb = bytearray()
    for y in range(height):
        for x in range(x_offset, x_offset + width):
            distance = (x - (step + y // 2)) % total_width
            if distance == 0:
                rgb.extend((90, 160, 255))
            elif distance == total_width - 1:
                rgb.extend((16, 56, 120))
            else:
                rgb.extend((0, 0, 0))
    return rgb


def send_frame(sock, frame, group, sequence, cid):
    universe = group * 7 + 1
    channels = PIXELS_PER_UNIVERSE * 3
    for offset in range(0, len(frame), channels):
        destination = f'239.255.{universe >> 8}.{universe & 255}'
        sock.sendto(packet(universe, sequence, cid, frame[offset:offset + channels]),
                    (destination, PORT))
        universe += 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--left', type=int, default=12, help='Left panel width')
    parser.add_argument('--right', type=int, default=14, help='Right panel width')
    parser.add_argument('--height', type=int, default=14, help='Common panel height')
    parser.add_argument('--groups', type=int, nargs=2, default=(1, 2),
                        metavar=('LEFT', 'RIGHT'), help='E1.31 groups (default: 1 2)')
    parser.add_argument('--interface', type=socket.inet_aton,
                        help='Sender IPv4 address on the panel network')
    parser.add_argument('--seconds', type=float, default=20, help='Test duration')
    args = parser.parse_args()
    if min(args.left, args.right, args.height) < 1 or max(args.left, args.right) * args.height > 1190:
        parser.error('Each panel must contain between 1 and 1190 pixels')
    if len(set(args.groups)) != 2 or any(group not in range(10) for group in args.groups):
        parser.error('Choose two different groups between 0 and 9')
    if not 0 < args.seconds <= 3600:
        parser.error('Duration must be between 0 and 3600 seconds')

    width = args.left + args.right
    cid = uuid.uuid4().bytes
    start = time.monotonic()
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 1)
        if args.interface:
            sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, args.interface)
        step = 0
        while time.monotonic() - start < args.seconds:
            left = panel_frame(0, args.left, args.height, width, step)
            right = panel_frame(args.left, args.right, args.height, width, step)
            send_frame(sock, left, args.groups[0], step & 255, cid)
            send_frame(sock, right, args.groups[1], step & 255, cid)
            step += 1
            time.sleep(max(0, start + step / 15 - time.monotonic()))


if __name__ == '__main__':
    main()
