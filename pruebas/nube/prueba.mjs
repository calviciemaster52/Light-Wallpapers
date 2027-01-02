// Prueba de la nube con dos PC, el servidor de verdad y una red que falla. Uso: node pruebas/nube/prueba.mjs <prueba.exe> [lo que haya que poner delante, como wine64]
// En Windows: cl con los mismos ajustes que compilar.cmd, pruebas\nube\prueba.cpp y todos los src\*.cpp. En servidor/ hace falta «npm ci».
import { createServer, request } from 'node:http';
import { spawn } from 'node:child_process';
import { copyFileSync, mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { arranca } from '../../servidor/pruebas/local.mjs';
const [exe, ...antes] = process.argv.slice(2), { mf, url } = await arranca(), raiz = mkdtempSync(join(tmpdir(), 'nube-')); let modo = '', veces = {}, mal = 0;
const pasa = createServer((p, r) => {
  const trozos = []; p.on('data', d => trozos.push(d)); p.on('end', () => {
    const k = p.method + p.url, corta = modo === 'malared' && /nube/.test(k) && (veces[k] = (veces[k] ?? 0) + 1) % 3; if (corta === 1) return p.socket.destroy();      // la primera vez ni llega
    if (modo === 'sinella' && /nube/.test(p.url)) return r.writeHead(404, { 'content-type': 'application/json' }).end('{"error":"no_existe"}');
    const q = request(url + p.url, { method: p.method, headers: { ...p.headers, host: new URL(url).host } }, s => { const b = []; s.on('data', d => b.push(d)); s.on('end', () => {
      let c = Buffer.concat(b); if (corta === 2) return p.socket.destroy();      // la segunda llega, pero se pierde la respuesta
      if (modo === 'vieja' && p.url === '/v1/nube') c = Buffer.from(JSON.stringify({ ...JSON.parse(c), version: 1 })); if (modo === 'rota' && p.method === 'GET' && /archivos/.test(p.url)) c[c.length >> 1] ^= 1;
      const h = { ...s.headers, 'content-length': c.length }; delete h['transfer-encoding']; delete h['content-encoding']; r.writeHead(s.statusCode, h).end(c); }); });
    q.on('error', () => p.socket.destroy()); q.end(Buffer.concat(trozos));
  });
}); await new Promise(r => pasa.listen(0, '127.0.0.1', r)); const puerta = `http://127.0.0.1:${pasa.address().port}`;
const de = pc => join(raiz, pc, 'prueba.exe'); for (const n of ['a', 'b']) { mkdirSync(join(raiz, n)); writeFileSync(join(raiz, n, 'config.ini'), ''); copyFileSync(exe, de(n)); }      // con config.ini al lado, cada copia guarda lo suyo en su carpeta
async function paso(pc, nombre, codigo = '', como = '') {
  modo = como; console.log(`-- ${nombre} (PC ${pc})`); const h = spawn(antes[0] ?? de(pc), [...antes.slice(1), ...(antes.length ? [de(pc)] : []), nombre, codigo], { env: { ...process.env, FONDO_SERVIDOR: puerta }, stdio: ['ignore', 'pipe', 'ignore'] }); let s = ''; h.stdout.on('data', d => s += d);
  const n = await new Promise(r => h.on('close', r)); mal += n ?? 1; console.log(s.replace(/^=.*\n?/gm, '').trimEnd()); if (n && !/FALLA/.test(s)) console.log('se ha cerrado con', n); modo = ''; return /^=(\S+)/m.exec(s)?.[1];
}
const pide = async (ruta, d, token) => (await fetch(url + ruta, { method: 'POST', headers: { 'content-type': 'application/json', ...(token && { authorization: 'Bearer ' + token }) }, body: JSON.stringify(d) })).json();
const estira = async (clave, sal) => Buffer.from(await crypto.subtle.deriveBits({ name: 'PBKDF2', hash: 'SHA-256', salt: Buffer.from(sal, 'hex'), iterations: 600000 }, await crypto.subtle.importKey('raw', new TextEncoder().encode(clave), 'PBKDF2', false, ['deriveBits']), 256)).toString('hex');

let codigo = await paso('a', 'empezar'); await paso('b', 'otro'); await paso('a', 'vuelta'); codigo = await paso('b', 'fuera', codigo);
{ const { sal } = await pide('/v1/sal', { usuario: 'maria' }), actual = await estira('tercera contraseña', sal), { token } = await pide('/v1/entrar', { usuario: 'maria', clave: actual }), nueva = 'ab'.repeat(16); const r = await pide('/v1/clave', { actual, sal: nueva, clave: await estira('contraseña larga', nueva) }, token); if (r.error) { mal++; console.log('FALLA cambiar la contraseña como la 7.3', r); } }
await paso('a', 'antigua', codigo); await paso('a', 'cero'); await paso('b', 'ajena'); await paso('b', 'lleno'); await paso('b', 'corte'); await paso('b', 'malared', '', 'malared'); await paso('b', 'vieja', '', 'vieja'); await paso('b', 'rota', '', 'rota'); await paso('b', 'sinella', '', 'sinella'); await paso('b', 'cero'); await paso('a', 'llave'); await paso('b', 'apagar');
console.log(mal ? `${mal} fallan` : 'Todo bien'); pasa.close(); pasa.closeAllConnections(); await mf.dispose(); rmSync(raiz, { recursive: true, force: true, maxRetries: 5 }); process.exit(mal ? 1 : 0);
