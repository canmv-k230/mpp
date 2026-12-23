#!/usr/bin/env python3
"""Exercise kernel/sensor/bridge (sensor_bridge.c and the gmsl2 driver) on
the host, with AddressSanitizer and UndefinedBehaviorSanitizer.

gmsl2/gmsl2_test.c compiles the production files unmodified against stubs of
the MPP and RT-Thread surface and mocks the deserializer, both serializers
and the host I2C bus. Each configuration below is a separate build, because
the options are Kconfig choices.

The tests check register values, lock handling, retries and the bus lock
rules. They do not validate the physical GMSL2, I2C or CSI-2 signals.
"""

from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BRIDGE = ROOT / "kernel/sensor/bridge"

CONFIGS = {
    "default": [],
    "kconfig-defaults": [
        "RATE_AUTO", "TX_RATE=12", "SOURCE_VC=0", "CLK_OFF",
        "I2C_WRITE_DELAY_MS=0", "MAX96716A_ADDR=0x28", "MAX9296A_ADDR=0x48",
        "SER_ADDR=0x40", "ALIAS_ADDR=0x32",
    ],
    "tx-1500m": ["TX_RATE=15"],
    "clk-25m": ["REFGEN=0"],
    "rate-3g-stp": ["RATE_3G", "STP"],
    "link-b-first": ["LINK_B_FIRST"],
    "rate-auto": ["RATE_AUTO"],
    "rate-auto-link-b-first": ["RATE_AUTO", "LINK_B_FIRST"],
    "no-camera-reset": ["CAMERA_RESET_MFP=-1"],
    "forward-uart": ["FORWARD_UART"],
    "forward-uart-link-b-first": ["FORWARD_UART", "LINK_B_FIRST"],
    "forward-uart-no-reset": ["FORWARD_UART", "CAMERA_RESET_MFP=-1"],
    "forward-spi": ["FORWARD_SPI"],
    "forward-spi-link-b-first": ["FORWARD_SPI", "LINK_B_FIRST"],
    "cam-io-lock-errb": ["CAM_IO_MFP_A=1", "CAM_IO_MFP_B=4"],
    "cam-io-mfp5": ["CAM_IO_MFP_A=5"],
    "cam-io-mfp0": ["CAM_IO_MFP_A=0", "LINK_B_FIRST"],
    "write-delay-0": ["I2C_WRITE_DELAY_MS=0"],
    "write-delay-3": ["I2C_WRITE_DELAY_MS=3"],
    "addr-overlap": ["ALIAS_ADDR=0x42"],
}

EXTRA_DEFS = {
    "kconfig-defaults": ["TEST_UNCROSSED", "TEST_NONCONT_A"],
    "addr-overlap": ["TEST_ADDR_OVERLAP"],
}


def main():
    failed = []
    with tempfile.TemporaryDirectory(prefix="mpp-gmsl2-") as tmp:
        for name, options in CONFIGS.items():
            binary = Path(tmp) / name
            cmd = ["cc", "-std=c99", "-g", "-Wall", "-Wextra", "-Werror",
                   "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                   f"-I{HERE / 'gmsl2/stubs'}", f"-I{BRIDGE}", f"-I{BRIDGE / 'gmsl2'}"]
            cmd += [f"-DCONFIG_MPP_SENSOR_BRIDGE_GMSL2_{o}" for o in options]
            cmd += [f"-D{d}" for d in EXTRA_DEFS.get(name, [])]
            cmd += [str(HERE / "gmsl2/gmsl2_test.c"), "-o", str(binary)]
            build = subprocess.run(cmd, capture_output=True, text=True)
            run = build.returncode == 0 and subprocess.run(
                [str(binary)], capture_output=True, text=True)
            if build.returncode or run.returncode:
                failed.append(name)
                print(f"FAIL {name}")
                print(build.stderr if build.returncode else run.stdout + run.stderr)
            else:
                print(f"PASS {name}")
    if failed:
        sys.exit(f"{len(failed)} of {len(CONFIGS)} configurations failed: {', '.join(failed)}")


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    main()
