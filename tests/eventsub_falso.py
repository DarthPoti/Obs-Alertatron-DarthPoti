#!/usr/bin/env python3
# Alertatron by DarthPoti - servidor EventSub falso para pruebas.
# WebSocket en 127.0.0.1:8765 y "Helix" (suscripciones) en 127.0.0.1:8766.
# Escenario: saludo -> suscripciones -> eventos (uno repetido) -> aviso de
# reconexion -> eventos -> corte brusco -> debe volver a suscribirse.
import asyncio, json, uuid, threading, sys
from http.server import BaseHTTPRequestHandler, HTTPServer
import websockets

subs = []
conn = 0

class Helix(BaseHTTPRequestHandler):
    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        subs.append((conn, body['type'], body['transport']['session_id']))
        self.send_response(202); self.end_headers(); self.wfile.write(b'{}')
    def log_message(self, *a): pass

def msg(t, payload, mid=None):
    return json.dumps({"metadata": {"message_id": mid or str(uuid.uuid4()), "message_type": t,
            "message_timestamp": "2026-12-09T00:00:00Z"}, "payload": payload})

def notif(t, event, mid=None):
    return msg("notification", {"subscription": {"type": t}, "event": event}, mid)

async def handler(ws):
    global conn
    conn += 1
    n = conn
    await ws.send(msg("session_welcome", {"session": {"id": f"S{n}", "keepalive_timeout_seconds": 3}}))
    if n == 1:
        await asyncio.sleep(1.5)
        await ws.send(notif("channel.follow", {"user_name": "Seguidor1"}, "dup-1"))
        await ws.send(notif("channel.follow", {"user_name": "Seguidor1"}, "dup-1"))  # repetido
        await ws.send(notif("channel.cheer", {"user_name": "Bitero", "is_anonymous": False, "bits": 500, "message": "toma bits"}))
        await ws.send(notif("channel.subscription.message", {"user_name": "Fiel", "tier": "2000", "cumulative_months": 14, "message": {"text": "14 meses!"}}))
        await asyncio.sleep(4)  # sin nada: el keepalive no debe cortar antes de 3+5 s
        await ws.send(msg("session_keepalive", {}))
        await ws.send(msg("session_reconnect", {"session": {"id": "S1", "reconnect_url": "ws://127.0.0.1:8765/otra"}}))
        await asyncio.sleep(3)
    elif n == 2:
        await asyncio.sleep(1)
        await ws.send(notif("channel.raid", {"from_broadcaster_user_name": "Raider", "viewers": 42}))
        await asyncio.sleep(0.5)
        ws.transport.abort()
        return  # corte brusco
    elif n == 3:
        await asyncio.sleep(1.5)
        await ws.send(notif("channel.subscription.gift", {"user_name": None, "is_anonymous": True, "total": 5, "tier": "1000"}))
        await asyncio.sleep(10)

async def main():
    threading.Thread(target=HTTPServer(("127.0.0.1", 8766), Helix).serve_forever, daemon=True).start()
    async with websockets.serve(handler, "127.0.0.1", 8765):
        await asyncio.sleep(float(sys.argv[1]) if len(sys.argv) > 1 else 25)
    by = {}
    for c, t, s in subs:
        by.setdefault(c, []).append(t)
    print("SUSCRIPCIONES:", json.dumps(by))

asyncio.run(main())
