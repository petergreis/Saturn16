#!/bin/bash
# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
# Sets up a private Python environment (first run only) and starts the voicing runner.
set -e
cd "$(dirname "$0")"
if [ ! -x .venv/bin/python ]; then
  echo "First run: installing pedalboard into tools/voicing/.venv ..."
  python3 -m venv .venv
  .venv/bin/pip install --quiet --upgrade pip
  .venv/bin/pip install --quiet pedalboard numpy
fi
exec .venv/bin/python runner.py
