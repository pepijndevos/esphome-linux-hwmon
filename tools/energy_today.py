#!/usr/bin/env -S uv run --script
# /// script
# dependencies = ["websockets"]
# ///
"""Print a Mermaid bar chart of today's energy per Home Assistant sensor, e.g. for a PR description.

    HASS_TOKEN=... energy_today.py "☀️ Solar=sensor.solaredge_ac_energy_kwh" "RTX 5000=sensor.rtx_5000_energy"

HASS_URL defaults to http://homeassistant.local:8123.
"""

import asyncio
import json
import os
import sys
from datetime import datetime

import websockets


async def kwh_since(url, token, entity_ids, start):
    async with websockets.connect(url.replace("http", "ws", 1) + "/api/websocket", max_size=None) as ws:
        await ws.recv()
        await ws.send(json.dumps({"type": "auth", "access_token": token}))
        if json.loads(await ws.recv())["type"] != "auth_ok":
            sys.exit("Home Assistant authentication failed")
        await ws.send(json.dumps({
            "id": 1,
            "type": "recorder/statistics_during_period",
            "start_time": start.isoformat(),
            "statistic_ids": entity_ids,
            "period": "5minute",
            "types": ["change"],
            "units": {"energy": "kWh"},
        }))
        stats = json.loads(await ws.recv())["result"]
    for entity_id in set(entity_ids) - stats.keys():
        print(f"warning: no statistics today for {entity_id}", file=sys.stderr)
    return {e: sum(row["change"] or 0 for row in stats.get(e, [])) for e in entity_ids}


def main():
    bars = dict(arg.split("=", 1) for arg in sys.argv[1:])
    start = datetime.now().astimezone().replace(hour=0, minute=0, second=0, microsecond=0)
    url = os.environ.get("HASS_URL", "http://homeassistant.local:8123")
    kwh = asyncio.run(kwh_since(url, os.environ["HASS_TOKEN"], list(bars.values()), start))

    labels = ", ".join(json.dumps(label, ensure_ascii=False) for label in bars)
    values = ", ".join(f"{kwh[e]:.2f}" for e in bars.values())
    print(f"""```mermaid
xychart-beta
  title "Energy today, {start:%Y-%m-%d} (kWh)"
  x-axis [{labels}]
  y-axis "kWh"
  bar [{values}]
```""")


if __name__ == "__main__":
    main()
