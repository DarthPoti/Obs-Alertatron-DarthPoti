/* Alertatron by DarthPoti - rele de Kick (Cloudflare Workers + Durable Objects)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Kick solo entrega los eventos (seguidores, subs, kicks...) por webhook a una
 * URL publica. Este rele:
 *   1. Recibe los webhooks en /kick/webhook y comprueba la firma de Kick.
 *   2. Los reparte por WebSocket a cada OBS conectado a ese canal.
 *   3. Con el token de la APP (no hace falta que el streamer inicie sesion)
 *      suscribe el canal a los eventos la primera vez que alguien se conecta.
 *
 * El OBS se conecta a wss://alertatron.codepoti.com/kick/ws?canal=<slug>
 * y recibe mensajes JSON:
 *   {"t":"ok","canal":"slug","nombre":"Nombre","id":123}
 *   {"t":"ev","tipo":"channel.followed","id":"<id del mensaje>","datos":{...}}
 *   {"t":"error","motivo":"..."}
 * Si el OBS manda "ping" recibe "pong" (sin despertar al Durable Object). */

/* las pruebas locales pueden apuntar a un Kick falso (KICK_API_URL / KICK_ID_URL) */
let KICK_API = "https://api.kick.com";
let KICK_ID = "https://id.kick.com";
const VERSION = "1.0.0";

/* Eventos que interesan para alertas (sin chat: no hace falta y gasta) */
export const EVENTOS = [
	"channel.followed",
	"channel.subscription.new",
	"channel.subscription.renewal",
	"channel.subscription.gifts",
	"kicks.gifted",
	"channel.reward.redemption.updated",
	"livestream.status.updated",
];

/* Volver a comprobar las suscripciones de un canal cada 6 h como mucho
 * (Kick las quita si el webhook falla mas de un dia). */
const RECOMPROBAR_MS = 6 * 3600 * 1000;
const MAX_CONEXIONES_CANAL = 20;

const json = (obj, status = 200) =>
	new Response(JSON.stringify(obj), {
		status,
		headers: { "content-type": "application/json; charset=utf-8", "access-control-allow-origin": "*" },
	});

const slugValido = (s) => /^[a-zA-Z0-9_-]{2,40}$/.test(s);

/* ---------- firma de Kick ---------- */

let clavePublica = null; /* CryptoKey en memoria del isolate */
let clavePublicaHasta = 0;

function pemABytes(pem) {
	const b64 = pem.replace(/-----[^-]+-----/g, "").replace(/\s+/g, "");
	const bin = atob(b64);
	const out = new Uint8Array(bin.length);
	for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
	return out;
}

async function obtenerClave(forzar = false) {
	if (clavePublica && !forzar && Date.now() < clavePublicaHasta) return clavePublica;
	const r = await fetch(`${KICK_API}/public/v1/public-key`);
	if (!r.ok) throw new Error(`public-key ${r.status}`);
	const txt = await r.text();
	let pem = txt;
	try {
		const j = JSON.parse(txt);
		pem = (j.data && j.data.public_key) || j.public_key || txt;
	} catch (_) {
		/* ya es PEM */
	}
	clavePublica = await crypto.subtle.importKey(
		"spki",
		pemABytes(pem),
		{ name: "RSASSA-PKCS1-v1_5", hash: "SHA-256" },
		false,
		["verify"]
	);
	clavePublicaHasta = Date.now() + 6 * 3600 * 1000;
	return clavePublica;
}

export async function firmaValida(idMensaje, marca, cuerpo, firmaB64, obtener = obtenerClave) {
	if (!idMensaje || !marca || !firmaB64) return false;
	let firma;
	try {
		firma = Uint8Array.from(atob(firmaB64), (c) => c.charCodeAt(0));
	} catch (_) {
		return false;
	}
	const datos = new TextEncoder().encode(`${idMensaje}.${marca}.${cuerpo}`);
	const ok = await crypto.subtle.verify("RSASSA-PKCS1-v1_5", await obtener(false), firma, datos);
	if (ok) return true;
	/* Kick puede rotar la clave: se prueba una vez con la nueva */
	return crypto.subtle.verify("RSASSA-PKCS1-v1_5", await obtener(true), firma, datos);
}

/* ---------- Worker ---------- */

export default {
	async fetch(req, env, ctx) {
		if (env.KICK_API_URL) KICK_API = env.KICK_API_URL;
		if (env.KICK_ID_URL) KICK_ID = env.KICK_ID_URL;
		const url = new URL(req.url);
		const ruta = url.pathname.replace(/\/+$/, "") || "/";

		if (ruta === "/kick/webhook" && req.method === "POST") return webhook(req, env, ctx);

		if (ruta === "/kick/ws") {
			if (req.headers.get("Upgrade") !== "websocket")
				return json({ error: "Esta direccion es para el plugin Alertatron (WebSocket)." }, 426);
			const canal = (url.searchParams.get("canal") || "").trim().toLowerCase();
			if (!slugValido(canal)) return json({ error: "Canal de Kick no valido" }, 400);
			let info;
			try {
				info = await env.KICKAPP.get(env.KICKAPP.idFromName("app")).fetch(
					`https://app/canal?slug=${encodeURIComponent(canal)}`
				);
			} catch (e) {
				return json({ error: "Kick no responde, prueba en un momento" }, 502);
			}
			if (!info.ok) return new Response(info.body, { status: info.status, headers: info.headers });
			const datos = await info.json();
			const stub = env.CANAL.get(env.CANAL.idFromName(`kick:${datos.id}`));
			const h = new Headers(req.headers);
			h.set("x-canal", JSON.stringify(datos));
			return stub.fetch(new Request("https://canal/ws", { headers: h }));
		}

		if (ruta === "/kick/callback")
			return new Response(
				"<!doctype html><meta charset=utf-8><title>Alertatron</title><body style='font-family:sans-serif;background:#0b0f16;color:#e6ebf0;padding:40px'><h1>Alertatron by DarthPoti</h1><p>Ya puedes cerrar esta ventana.</p>",
				{ headers: { "content-type": "text/html; charset=utf-8" } }
			);

		if (ruta === "/" || ruta === "/estado")
			return json({ servicio: "Alertatron by DarthPoti · relé de Kick", version: VERSION, ok: true });

		return json({ error: "No existe" }, 404);
	},
};

async function webhook(req, env, ctx) {
	const cuerpo = await req.text();
	const id = req.headers.get("Kick-Event-Message-Id");
	const marca = req.headers.get("Kick-Event-Message-Timestamp");
	const firma = req.headers.get("Kick-Event-Signature");
	const tipo = req.headers.get("Kick-Event-Type") || "";
	let ok = false;
	try {
		ok = await firmaValida(id, marca, cuerpo, firma);
	} catch (e) {
		console.log("firma: no se pudo comprobar", e.message);
		/* sin clave publica no se puede comprobar: 500 para que Kick reintente */
		return json({ error: "clave" }, 500);
	}
	if (!ok) return json({ error: "firma" }, 400);
	let datos;
	try {
		datos = JSON.parse(cuerpo);
	} catch (_) {
		return json({ ok: true });
	}
	const emisor = datos && datos.broadcaster && datos.broadcaster.user_id;
	if (!emisor) return json({ ok: true });
	const stub = env.CANAL.get(env.CANAL.idFromName(`kick:${emisor}`));
	/* se responde enseguida: Kick quita la suscripcion si el webhook falla */
	ctx.waitUntil(
		stub
			.fetch("https://canal/evento", {
				method: "POST",
				body: JSON.stringify({ t: "ev", tipo, id, datos }),
			})
			.catch((e) => console.log("reparto", e.message))
	);
	return json({ ok: true });
}

/* ---------- token de la app y datos de canales (uno para todo el rele) ---------- */

export class KickApp {
	constructor(state, env) {
		this.state = state;
		this.env = env;
		this.token = null;
		this.tokenHasta = 0;
		this.cache = new Map(); /* slug -> {datos, hasta} */
	}

	async tokenApp(forzar = false) {
		if (!forzar && this.token && Date.now() < this.tokenHasta) return this.token;
		if (!this.env.KICK_CLIENT_ID || !this.env.KICK_CLIENT_SECRET) throw new Error("faltan las claves de Kick");
		const cuerpo = new URLSearchParams({
			grant_type: "client_credentials",
			client_id: this.env.KICK_CLIENT_ID,
			client_secret: this.env.KICK_CLIENT_SECRET,
		});
		const r = await fetch(`${KICK_ID}/oauth/token`, {
			method: "POST",
			headers: { "content-type": "application/x-www-form-urlencoded" },
			body: cuerpo,
		});
		if (!r.ok) throw new Error(`token ${r.status}`);
		const j = await r.json();
		this.token = j.access_token;
		this.tokenHasta = Date.now() + Math.max(60, (j.expires_in || 3600) - 300) * 1000;
		return this.token;
	}

	async kick(ruta, init = {}, reintento = true) {
		const tok = await this.tokenApp();
		const h = new Headers(init.headers || {});
		h.set("Authorization", `Bearer ${tok}`);
		h.set("Accept", "application/json");
		const r = await fetch(`${KICK_API}${ruta}`, { ...init, headers: h });
		if (r.status === 401 && reintento) {
			await this.tokenApp(true);
			return this.kick(ruta, init, false);
		}
		return r;
	}

	async fetch(req) {
		if (this.env.KICK_API_URL) KICK_API = this.env.KICK_API_URL;
		if (this.env.KICK_ID_URL) KICK_ID = this.env.KICK_ID_URL;
		const url = new URL(req.url);
		try {
			if (url.pathname === "/canal") return await this.canal(url.searchParams.get("slug"));
			if (url.pathname === "/suscribir") return await this.suscribir(Number(url.searchParams.get("id")));
		} catch (e) {
			console.log("KickApp", e.message);
			return json({ error: "Kick no responde, prueba en un momento" }, 502);
		}
		return json({ error: "No existe" }, 404);
	}

	async canal(slug) {
		const c = this.cache.get(slug);
		if (c && Date.now() < c.hasta) return json(c.datos);
		const r = await this.kick(`/public/v1/channels?slug=${encodeURIComponent(slug)}`);
		if (!r.ok) return json({ error: `Kick respondio ${r.status}` }, 502);
		const j = await r.json();
		const ch = j.data && j.data[0];
		if (!ch || !ch.broadcaster_user_id) return json({ error: "Ese canal de Kick no existe" }, 404);
		const datos = { id: ch.broadcaster_user_id, canal: ch.slug || slug, nombre: ch.slug || slug };
		this.cache.set(slug, { datos, hasta: Date.now() + 3600 * 1000 });
		if (this.cache.size > 5000) this.cache.clear();
		return json(datos);
	}

	/* Deja el canal suscrito a EVENTOS (solo pide los que falten) */
	async suscribir(id) {
		if (!id) return json({ error: "id" }, 400);
		const r = await this.kick(`/public/v1/events/subscriptions?broadcaster_user_id=${id}`);
		if (!r.ok) return json({ error: `listar ${r.status}` }, 502);
		const j = await r.json();
		const ya = new Set((j.data || []).filter((s) => s.broadcaster_user_id === id).map((s) => s.event));
		const faltan = EVENTOS.filter((e) => !ya.has(e));
		if (!faltan.length) return json({ ok: true, nuevas: 0 });
		const p = await this.kick("/public/v1/events/subscriptions", {
			method: "POST",
			headers: { "content-type": "application/json" },
			body: JSON.stringify({
				broadcaster_user_id: id,
				method: "webhook",
				events: faltan.map((name) => ({ name, version: 1 })),
			}),
		});
		const txt = await p.text();
		if (!p.ok) return json({ error: `suscribir ${p.status}`, detalle: txt.slice(0, 300) }, 502);
		return json({ ok: true, nuevas: faltan.length });
	}
}

/* ---------- un Durable Object por canal: guarda los OBS conectados ---------- */

export class Canal {
	constructor(state, env) {
		this.state = state;
		this.env = env;
		this.state.setWebSocketAutoResponse(new WebSocketRequestResponsePair("ping", "pong"));
	}

	async fetch(req) {
		const url = new URL(req.url);
		if (url.pathname === "/evento") {
			const txt = await req.text();
			for (const ws of this.state.getWebSockets()) {
				try {
					ws.send(txt);
				} catch (_) {
					/* cerrado */
				}
			}
			return json({ ok: true });
		}
		if (url.pathname === "/ws") {
			const datos = JSON.parse(req.headers.get("x-canal") || "{}");
			const abiertos = this.state.getWebSockets();
			if (abiertos.length >= MAX_CONEXIONES_CANAL) {
				/* se cierra el mas antiguo: suele ser un OBS que ya no existe */
				try {
					abiertos[0].close(1000, "demasiadas conexiones");
				} catch (_) {}
			}
			const par = new WebSocketPair();
			this.state.acceptWebSocket(par[1]);
			let aviso = null;
			try {
				await this.asegurarSuscripcion(datos.id);
			} catch (e) {
				aviso = e.message;
			}
			par[1].send(JSON.stringify({ t: "ok", canal: datos.canal, nombre: datos.nombre, id: datos.id, aviso }));
			return new Response(null, { status: 101, webSocket: par[0] });
		}
		return json({ error: "No existe" }, 404);
	}

	async asegurarSuscripcion(id) {
		const ult = (await this.state.storage.get("suscrito")) || 0;
		if (Date.now() - ult < RECOMPROBAR_MS) return;
		const r = await this.env.KICKAPP.get(this.env.KICKAPP.idFromName("app")).fetch(
			`https://app/suscribir?id=${id}`
		);
		if (!r.ok) {
			const j = await r.json().catch(() => ({}));
			throw new Error(j.error || `suscribir ${r.status}`);
		}
		await this.state.storage.put("suscrito", Date.now());
	}

	webSocketMessage(ws, msg) {
		/* el plugin no manda nada mas que "ping" (respondido solo) */
	}

	webSocketClose(ws, code, reason) {
		try {
			ws.close(code, reason);
		} catch (_) {}
	}

	webSocketError(ws) {
		try {
			ws.close(1011, "error");
		} catch (_) {}
	}
}
