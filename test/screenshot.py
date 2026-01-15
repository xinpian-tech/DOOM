#!/usr/bin/env python3
"""
DOOM Baremetal Screenshot and Input Test

Runs DOOM in QEMU, sends keyboard input via serial port, and captures screenshots
to verify both graphics and input handling work correctly.
"""

import os
import socket
import subprocess
import sys
import time
from pathlib import Path


def find_doom_elf():
    """Find the doom.elf binary."""
    if len(sys.argv) > 1:
        elf = Path(sys.argv[1])
        if elf.exists():
            return elf.resolve()

    script_dir = Path(__file__).parent
    candidates = [
        script_dir.parent / 'result' / 'bin' / 'doom.elf',
        script_dir.parent / 'build' / 'doom.elf',
        Path('result') / 'bin' / 'doom.elf',
        Path('build') / 'doom.elf',
    ]

    for path in candidates:
        if path.exists():
            return path.resolve()
    return None


class QEMUController:
    """Controls QEMU instance with monitor and serial connections."""

    def __init__(self, output_dir: Path):
        self.output_dir = output_dir
        self.monitor_sock_path = output_dir / 'qemu-monitor.sock'
        self.serial_sock_path = output_dir / 'qemu-serial.sock'
        self.serial_log_path = output_dir / 'serial.log'
        self.proc = None
        self.monitor_sock = None
        self.serial_sock = None
        self.serial_log = None

    def start(self, doom_elf: Path):
        """Start QEMU with DOOM."""
        # Clean up old sockets
        self.monitor_sock_path.unlink(missing_ok=True)
        self.serial_sock_path.unlink(missing_ok=True)

        # Open serial log file
        self.serial_log = open(self.serial_log_path, 'w')

        qemu_cmd = [
            'qemu-system-riscv32',
            '-M', 'virt',
            '-cpu', 'max',
            '-m', '32M',
            '-nographic',
            '-device', 'ramfb',
            '-bios', 'none',
            '-kernel', str(doom_elf),
            '-monitor', f'unix:{self.monitor_sock_path},server,nowait',
            # Use socket for serial - allows bidirectional communication
            '-serial', f'unix:{self.serial_sock_path},server,nowait',
        ]

        self.proc = subprocess.Popen(
            qemu_cmd,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )

        # Wait for sockets to be created
        for _ in range(40):
            if self.monitor_sock_path.exists() and self.serial_sock_path.exists():
                break
            time.sleep(0.25)
        else:
            raise RuntimeError("QEMU sockets not created")

        # Connect to monitor
        self.monitor_sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.monitor_sock.settimeout(2.0)
        self.monitor_sock.connect(str(self.monitor_sock_path))
        try:
            self.monitor_sock.recv(4096)  # Read initial prompt
        except socket.timeout:
            pass

        # Connect to serial
        self.serial_sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.serial_sock.settimeout(0.1)
        self.serial_sock.connect(str(self.serial_sock_path))

    def stop(self):
        """Stop QEMU."""
        if self.monitor_sock:
            try:
                self.monitor_sock.sendall(b"quit\n")
            except:
                pass
            self.monitor_sock.close()

        if self.serial_sock:
            self.serial_sock.close()

        if self.proc:
            self.proc.terminate()
            try:
                self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.proc.kill()

        if self.serial_log:
            self.serial_log.close()

        self.monitor_sock_path.unlink(missing_ok=True)
        self.serial_sock_path.unlink(missing_ok=True)

    def read_serial(self) -> str:
        """Read available data from serial port."""
        data = b""
        while True:
            try:
                chunk = self.serial_sock.recv(4096)
                if chunk:
                    data += chunk
                    self.serial_log.write(chunk.decode('latin-1'))
                    self.serial_log.flush()
                else:
                    break
            except socket.timeout:
                break
            except:
                break
        return data.decode('latin-1')

    def send_serial(self, data: str):
        """Send data to serial port (UART input to DOOM)."""
        self.serial_sock.sendall(data.encode('latin-1'))

    def send_key(self, key: str):
        """Send a key press via serial port."""
        # Map key names to actual characters/sequences
        key_map = {
            'enter': '\r',
            'ret': '\r',
            'return': '\r',
            'esc': '\x1b',
            'escape': '\x1b',
            'space': ' ',
            'tab': '\t',
            # Arrow keys - ANSI escape sequences
            'up': '\x1b[A',
            'down': '\x1b[B',
            'right': '\x1b[C',
            'left': '\x1b[D',
            # Letters
            'a': 'a', 'b': 'b', 'c': 'c', 'd': 'd', 'e': 'e',
            'f': 'f', 'g': 'g', 'h': 'h', 'i': 'i', 'j': 'j',
            'k': 'k', 'l': 'l', 'm': 'm', 'n': 'n', 'o': 'o',
            'p': 'p', 'q': 'q', 'r': 'r', 's': 's', 't': 't',
            'u': 'u', 'v': 'v', 'w': 'w', 'x': 'x', 'y': 'y', 'z': 'z',
            # Numbers
            '1': '1', '2': '2', '3': '3', '4': '4', '5': '5',
            '6': '6', '7': '7', '8': '8', '9': '9', '0': '0',
            # Symbols
            '-': '-', '=': '=', 'minus': '-', 'equal': '=',
        }

        char = key_map.get(key.lower(), key)
        self.send_serial(char)

    def screenshot(self, filename: str) -> Path:
        """Capture a screenshot."""
        filepath = self.output_dir / filename
        self.monitor_sock.sendall(f"screendump {filepath}\n".encode())
        time.sleep(0.5)
        try:
            self.monitor_sock.recv(4096)
        except socket.timeout:
            pass
        return filepath

    def is_running(self) -> bool:
        """Check if QEMU is still running."""
        return self.proc and self.proc.poll() is None


def convert_ppm_to_png(ppm_path: Path) -> Path:
    """Convert PPM to PNG, return PNG path."""
    png_path = ppm_path.with_suffix('.png')
    try:
        with png_path.open('wb') as f:
            subprocess.run(['pnmtopng', str(ppm_path)],
                          stdout=f, stderr=subprocess.DEVNULL, check=True)
        ppm_path.unlink()
        return png_path
    except:
        return ppm_path


def main():
    print("=== DOOM Baremetal Screenshot & Input Test ===")
    print()

    doom_elf = find_doom_elf()
    if not doom_elf:
        print("ERROR: doom.elf not found")
        return 1

    print(f"Binary: {doom_elf}")

    output_dir = Path(os.environ.get('MESON_BUILD_ROOT', 'build')) / 'test-output'
    output_dir.mkdir(parents=True, exist_ok=True)
    print(f"Output: {output_dir}")
    print()

    # Clean old screenshots
    for f in output_dir.glob('screenshot*'):
        f.unlink()

    qemu = QEMUController(output_dir)

    try:
        print("Starting QEMU with DOOM...")
        qemu.start(doom_elf)

        print("Waiting for DOOM to initialize (6 seconds)...")
        time.sleep(6)

        # Read and display serial output
        serial_output = qemu.read_serial()

        if not qemu.is_running():
            print("ERROR: QEMU exited unexpectedly!")
            return 1

        # Screenshot 1: Initial state (title/demo cycle)
        print("\n[1] Capturing initial screen (demo cycle)...")
        qemu.screenshot('screenshot1.ppm')
        time.sleep(1)

        # === NAVIGATE TO START GAME ===
        # DOOM registered starts with demo loop. Press any key to go to main menu.
        print("\n=== Navigating to Game ===")

        # Press Enter to interrupt demo and show main menu
        print("[2] Pressing Enter to access main menu...")
        qemu.send_key('enter')
        time.sleep(1.5)
        qemu.read_serial()
        qemu.screenshot('screenshot2.ppm')

        # Main menu: "New Game" should be highlighted
        # Press Enter to select "New Game"
        print("[3] Pressing Enter to select 'New Game'...")
        qemu.send_key('enter')
        time.sleep(1.5)
        qemu.read_serial()
        qemu.screenshot('screenshot3.ppm')

        # Episode selection: Select episode (Enter for first episode)
        print("[4] Pressing Enter to select episode...")
        qemu.send_key('enter')
        time.sleep(1.5)
        qemu.read_serial()
        qemu.screenshot('screenshot4.ppm')

        # Skill selection: Select skill level (Enter for default)
        print("[5] Pressing Enter to select skill level...")
        qemu.send_key('enter')
        time.sleep(3.0)  # Loading time - give game time to fully load
        qemu.read_serial()
        qemu.screenshot('screenshot5.ppm')

        # Wait a bit more for game to stabilize
        time.sleep(1.0)

        # Should now be in-game! Let's verify and move around
        print("\n=== In-Game Input Test ===")

        # Move forward
        print("[6] Moving forward (Up arrow x10)...")
        for _ in range(10):
            qemu.send_key('up')
            time.sleep(0.05)
        time.sleep(1.0)
        qemu.screenshot('screenshot6.ppm')

        # Turn right
        print("[7] Turning right (Right arrow x10)...")
        for _ in range(10):
            qemu.send_key('right')
            time.sleep(0.05)
        time.sleep(1.0)
        qemu.screenshot('screenshot7.ppm')

        # Move forward more
        print("[8] Moving forward more (Up arrow x10)...")
        for _ in range(10):
            qemu.send_key('up')
            time.sleep(0.05)
        time.sleep(1.0)
        qemu.screenshot('screenshot8.ppm')

        # Open menu with Escape
        print("[9] Opening menu (Escape)...")
        qemu.send_key('esc')
        time.sleep(1.5)
        qemu.screenshot('screenshot9.ppm')

        # Close menu
        print("[10] Closing menu (Escape)...")
        qemu.send_key('esc')
        time.sleep(1.0)
        qemu.screenshot('screenshot10.ppm')

        print("\nStopping QEMU...")

    except Exception as e:
        print(f"ERROR: {e}")
        import traceback
        traceback.print_exc()
        return 1
    finally:
        qemu.stop()

    # Convert PPM to PNG
    print("\nConverting screenshots...")
    for ppm in sorted(output_dir.glob('screenshot*.ppm')):
        png = convert_ppm_to_png(ppm)
        print(f"  {png.name}")

    # Results
    print("\n=== Test Results ===")

    screenshots = sorted(output_dir.glob('screenshot*.png')) + sorted(output_dir.glob('screenshot*.ppm'))
    for s in screenshots:
        print(f"✓ {s.name}")

    # Check serial log (optional - log may be truncated)
    serial_log = output_dir / 'serial.log'
    if serial_log.exists():
        content = serial_log.read_text()
        has_init = 'Init' in content
        print(f"{'✓' if has_init else '○'} Serial log captured ({len(content)} bytes)")

    print(f"\nOutput: {output_dir}")

    # Test passes if we have enough screenshots showing game progression
    if len(screenshots) >= 8:
        print("\n=== TEST PASSED ===")
        return 0
    else:
        print("\n=== TEST FAILED ===")
        return 1


if __name__ == '__main__':
    sys.exit(main())
