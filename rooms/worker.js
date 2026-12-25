import { DurableObject } from 'cloudflare:workers'

const letters = 'ABCDEFGHJKMNPQRSTUVWXYZ23456789'
const life = 60_000
const reply = (status, body = {}) => Response.json(body, { status })
const isAddress = text => typeof text === 'string' && /^(\d{1,3}\.){3}\d{1,3}:\d{1,5}$/.test(text)

export class Room extends DurableObject {
  async host(token, addresses) {
    const now = Date.now(), old = await this.live()
    if (old && old.token !== token) return null
    const room = { token, addresses, guest: old?.guest ?? null, until: now + life }
    if (!old || old.until - now < life / 2 || String(old.addresses) !== String(addresses)) await this.keep(room)
    return { guest: room.guest }
  }

  async join(addresses) {
    const room = await this.live()
    if (!room) return null
    room.guest = { number: (room.guest?.number ?? 0) + 1, addresses }
    await this.keep(room)
    return room.addresses
  }

  async close(token) {
    if ((await this.live())?.token === token) await this.ctx.storage.deleteAll()
  }

  async mayGuess() {
    const minute = Math.floor(Date.now() / 60_000)
    if (this.minute !== minute) [this.minute, this.guesses] = [minute, 0]
    return ++this.guesses <= 20
  }

  async live() {
    const room = await this.ctx.storage.get('room')
    return room?.until > Date.now() ? room : null
  }

  async keep(room) {
    this.ctx.storage.put('room', room)
    await this.ctx.storage.setAlarm(room.until)
  }

  async alarm() {
    const room = await this.live()
    if (room) await this.ctx.storage.setAlarm(room.until)
    else await this.ctx.storage.deleteAll()
  }
}

function newCode() {
  const draw = crypto.getRandomValues(new Uint32Array(5))
  return Array.from(draw, value => letters[value % letters.length]).join('')
}

export default {
  async fetch(request, env) {
    const [, root, code, action] = new URL(request.url).pathname.split('/')
    if (request.method !== 'POST' || root !== 'rooms') return reply(404)
    const caller = request.headers.get('CF-Connecting-IP') ?? 'local'
    if (!(await env.CALLS.limit({ key: caller })).success) return reply(429)
    const text = await request.text()
    let body
    try { body = JSON.parse(text.slice(0, 2000)) } catch { return reply(400) }
    const { addresses, token } = body ?? {}
    if (!Array.isArray(addresses) || addresses.length > 8 || !addresses.every(isAddress)) return reply(400)

    if (!code) {
      const token = crypto.randomUUID()
      for (let attempt = 0; attempt < 5; attempt++) {
        const code = newCode(), room = env.ROOMS.getByName(code)
        if (await room.host(token, addresses)) return reply(200, { code, token })
      }
      return reply(503)
    }
    if (code.length !== 5 || [...code].some(letter => !letters.includes(letter))) return reply(404)
    const room = env.ROOMS.getByName(code)
    if (action === 'join') {
      const home = caller.split(':').slice(0, 4).join(':')
      if (!await env.ROOMS.getByName(`guesses ${home}`).mayGuess()) return reply(429)
      const host = await room.join(addresses)
      return host ? reply(200, { addresses: host }) : reply(404)
    }
    if (typeof token !== 'string') return reply(400)
    if (action === 'close') return room.close(token).then(() => reply(200))
    const state = await room.host(token, addresses)
    return state ? reply(200, state) : reply(404)
  },
}
