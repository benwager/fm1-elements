// SPDX-License-Identifier: GPL-3.0-only
// Cross-check the installer, Hub metadata and device package from the same build.
const assert = require('node:assert/strict')
const fs = require('node:fs')
const config = require('../firmware.json')
const hub = require('../fmhub.json')
const build = require('../build/web/build.json')

async function check() {
  const parser = fs.readFileSync('web/fm1pkg.js').toString('base64')
  const { productOf } = await import('data:text/javascript;base64,' + parser)
  const firmware = fs.readFileSync('build/elements-' + config.version + '.fwsc')
  assert(build.ok && build.fwsc && build.wasm)
  assert.equal(config.version, build.version)
  assert.equal(build.name, hub.displayname)
  assert.equal(productOf(firmware), build.identity)
  assert.match(build.identity, /^FM-1_9[0-9]{2}(?:[0-9]{6})?$/)
  assert(firmware.equals(fs.readFileSync('build/web/firmware.fwsc')))
  assert(hub.devices.includes('m-vave-fm-1'))
  assert(hub.what.length > 0 && hub.what.length <= 300)
  assert(hub.sounds && hub.kinds.length)
  const card = fs.readFileSync(hub.image)
  assert.equal(card.toString('hex', 0, 8), '89504e470d0a1a0a')
  const size = card.readUInt32BE(16)
  assert(size === card.readUInt32BE(20) && size >= 240 && size <= 1024 && card.length <= 300000)
  console.log(config.name, build.version, build.identity, 'package and listing passed')
}

check().catch(error => {
  console.error(error)
  process.exitCode = 1
})
