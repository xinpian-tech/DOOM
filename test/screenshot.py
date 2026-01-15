#!/usr/bin/env python3
"""
DOOM Baremetal Screenshot Test

Runs DOOM in QEMU and captures screenshots to verify graphics work.
"""

import os
import socket
import subprocess
import sys
import time
from pathlib import Path


def find_doom_elf():
    """Find the doom.elf binary."""
    # Check command line argument first
    if len(sys.argv) > 1:
        elf = Path(sys.argv[1])
        if elf.exists():
            return elf.resolve()

    # Check MESON_BUILD_ROOT
    build_root = os.environ.get('MESON_BUILD_ROOT')
    if build_root:
        elf = Path(build_root) / 'doom.elf'
        if elf.exists():
            return elf

    # Check common locations
    script_dir = Path(__file__).parent
    candidates = [
        script_dir.parent / 'result' / 'bin' / 'doom.elf',  # nix build output
        script_dir.parent / 'build' / 'doom.elf',
        Path('result') / 'bin' / 'doom.elf',
        Path('build') / 'doom.elf',
    ]

    for path in candidates:
        if path.exists():
            return path.resolve()

    return None


def send_monitor_command(sock_path: Path, command: str, timeout: float = 2.0) -> str:
    """Send a command to QEMU monitor via unix socket."""
    try:
        sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        sock.settimeout(timeout)
        sock.connect(str(sock_path))

        # Read initial prompt
        try:
            sock.recv(4096)
        except socket.timeout:
            pass

        # Send command
        sock.sendall(f"{command}\n".encode())

        # Read response
        time.sleep(0.5)
        try:
            response = sock.recv(4096).decode()
        except socket.timeout:
            response = ""

        sock.close()
        return response
    except Exception as e:
        return f"Error: {e}"


def main():
    print("=== DOOM Baremetal Screenshot Test ===")
    print()

    # Find DOOM binary
    doom_elf = find_doom_elf()
    if not doom_elf:
        print("ERROR: doom.elf not found")
        print("Build with: meson compile -C build")
        return 1

    print(f"Binary: {doom_elf}")

    # Set up output directory
    build_root = os.environ.get('MESON_BUILD_ROOT', 'build')
    output_dir = Path(build_root) / 'test-output'
    output_dir.mkdir(parents=True, exist_ok=True)

    print(f"Output: {output_dir}")
    print()

    # Paths
    monitor_sock = output_dir / 'qemu-monitor.sock'
    serial_log = output_dir / 'serial.log'

    # Clean up previous run
    for f in [monitor_sock, serial_log]:
        f.unlink(missing_ok=True)
    for f in output_dir.glob('screenshot*'):
        f.unlink()

    # Start QEMU
    print("Starting QEMU with DOOM...")
    qemu_cmd = [
        'qemu-system-riscv32',
        '-M', 'virt',
        '-cpu', 'max',
        '-m', '32M',
        '-nographic',
        '-device', 'ramfb',
        '-bios', 'none',
        '-kernel', str(doom_elf),
        '-monitor', f'unix:{monitor_sock},server,nowait',
        '-serial', f'file:{serial_log}',
    ]

    try:
        qemu_proc = subprocess.Popen(
            qemu_cmd,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
    except FileNotFoundError:
        print("ERROR: qemu-system-riscv32 not found in PATH")
        return 1

    try:
        # Wait for QEMU to create monitor socket
        print("Waiting for QEMU to start...")
        for _ in range(20):
            if monitor_sock.exists():
                break
            time.sleep(0.5)
        else:
            print("ERROR: QEMU monitor socket not created")
            return 1

        # Wait for DOOM to initialize
        print("Waiting for DOOM to initialize (8 seconds)...")
        time.sleep(8)

        # Check QEMU is still running
        if qemu_proc.poll() is not None:
            print("ERROR: QEMU exited unexpectedly!")
            if serial_log.exists():
                print("Serial log:")
                print(serial_log.read_text())
            return 1

        # Capture screenshots
        screenshot1 = output_dir / 'screenshot1.ppm'
        screenshot2 = output_dir / 'screenshot2.ppm'

        print("Capturing screenshot 1...")
        send_monitor_command(monitor_sock, f'screendump {screenshot1}')
        time.sleep(1)

        print("Waiting 3 seconds for animation...")
        time.sleep(3)

        print("Capturing screenshot 2...")
        send_monitor_command(monitor_sock, f'screendump {screenshot2}')
        time.sleep(1)

        # Stop QEMU
        print("Stopping QEMU...")
        send_monitor_command(monitor_sock, 'quit')
        time.sleep(1)

    finally:
        # Ensure QEMU is terminated
        if qemu_proc.poll() is None:
            qemu_proc.terminate()
            try:
                qemu_proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                qemu_proc.kill()

        # Clean up socket
        monitor_sock.unlink(missing_ok=True)

    # Convert PPM to PNG if possible
    for ppm in output_dir.glob('screenshot*.ppm'):
        png = ppm.with_suffix('.png')
        try:
            subprocess.run(
                ['pnmtopng', str(ppm)],
                stdout=png.open('wb'),
                stderr=subprocess.DEVNULL,
                check=True,
            )
            ppm.unlink()
            print(f"Converted {ppm.name} -> {png.name}")
        except (subprocess.CalledProcessError, FileNotFoundError):
            pass  # Keep PPM if conversion fails

    # Check results
    print()
    print("=== Test Results ===")

    screenshots = list(output_dir.glob('screenshot1.*'))
    screenshot1_ok = len(screenshots) > 0

    screenshots2 = list(output_dir.glob('screenshot2.*'))
    screenshot2_ok = len(screenshots2) > 0

    if screenshot1_ok:
        print(f"✓ Screenshot 1: {screenshots[0].name}")
    else:
        print("✗ Screenshot 1: FAILED")

    if screenshot2_ok:
        print(f"✓ Screenshot 2: {screenshots2[0].name}")
    else:
        print("✗ Screenshot 2: FAILED")

    # Check serial log
    ramfb_ok = False
    if serial_log.exists():
        log_content = serial_log.read_text()
        if 'ramfb: initialized successfully' in log_content:
            print("✓ ramfb initialized successfully")
            ramfb_ok = True
        else:
            print("✗ ramfb initialization not confirmed")

    print()
    print(f"Output directory: {output_dir}")

    if screenshot1_ok and ramfb_ok:
        print()
        print("=== TEST PASSED ===")
        return 0
    else:
        print()
        print("=== TEST FAILED ===")
        if serial_log.exists():
            print()
            print("Serial log:")
            print(serial_log.read_text())
        return 1


if __name__ == '__main__':
    sys.exit(main())
