import socket
import struct
import time

HOST = "127.0.0.1"
PORT = 8080

MAGIC_HEADER = 0xDEADBEEF
DEVICE_ID = 0x123456789ABCDEF0

def pack_packet(seq_id: int, payload_str: str) -> bytes:
	payload_bytes = payload_str.encode('utf-8')
	payload_len = len(payload_bytes)

	# Big-endian formatting matching src/core/protocol.hpp:
	# >I  : uint32 (magic header)
	# >Q  : uint64 (device_id)
	# >I  : uint32 (sequence_id)
	# >H  : uint16 (payload_len)
	header = struct.pack(">IQIH", MAGIC_HEADER, DEVICE_ID, seq_id, payload_len)
	return header + payload_bytes

def main():
	print(f"Connecting to IoT Gatekeeper on {HOST}:{PORT}...")
	try:
		with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
			s.connect((HOST, PORT))
			print("Connected successfully!")

			messages = [
				"TEMP_SENSOR_OK:23.5C",
				"HUMIDITY_WARN:88%",
				"BATTERY_STATUS:98%",
				"SYSTEM_PING"
			]

			for i, msg in enumerate(messages, start=1):
				packet = pack_packet(seq_id=i, payload_str=msg)
				s.sendall(packet)
				print(f"Sent packet #{i}: '{msg}'")
				time.sleep(0.5)

		print("Test client finished sending packets.")
	except Exception as e:
		print(f"An error occurred: {e}")

if __name__ == "__main__":
	main()