#!/usr/bin/env python3
"""Embed a current Mozilla-derived CA bundle as a PROGMEM PEM string."""
from pathlib import Path
import sys

if len(sys.argv) != 3:
    raise SystemExit("usage: embed_ca_bundle.py INPUT_PEM OUTPUT_HEADER")

source = Path(sys.argv[1]).read_text(encoding="ascii")
if "-----BEGIN CERTIFICATE-----" not in source or "-----END CERTIFICATE-----" not in source:
    raise SystemExit("Input does not look like a PEM CA bundle.")
delimiter = "SPISAL_CERT_BUNDLE"
if delimiter in source:
    raise SystemExit("PEM unexpectedly contains the raw-string delimiter.")
header = (
    "#pragma once\n"
    "#include <pgmspace.h>\n"
    "static const char SPISAL_ROOT_CA_BUNDLE[] PROGMEM = R\""
    + delimiter + "(\"\n" + source.rstrip() + "\n)\"" + delimiter + "\";\n"
)
Path(sys.argv[2]).write_text(header, encoding="ascii")
print(f"Embedded {source.count('-----BEGIN CERTIFICATE-----')} CA certificates.")
