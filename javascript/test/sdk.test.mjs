// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync, writeFileSync, mkdtempSync, realpathSync, rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join, resolve} from 'node:path';
import {fileURLToPath} from 'node:url';
import {randomBytes, generateKeyPairSync} from 'node:crypto';
import {createRequire} from 'node:module';
import {execFileSync} from 'node:child_process';
import {Package, create, sign, version, readMetadata, presentation, readPresentationAsset, Presentation} from '@younglionorganization/ylplugin';

const root = resolve(fileURLToPath(new URL('../../', import.meta.url)));
const fixture = join(root, 'examples/artifacts/data.ylplugin');
const manifest = readFileSync(join(root, 'examples/data/plugin.ylspec'), 'utf8');
const resource = {path: 'catalog.json', file: join(root, 'examples/data/catalog.json'), media: 'application/json'};
const host = {id: 'xyz.example.data-viewer', api: '1.0', os: 'linux', arch: 'x86_64', runtimes: {data: '1.0'}, memory: 67108864};
const code = expected => error => error.code === expected;

test('a rejected native version stays rejected on subsequent calls', () => {
  const work = realpathSync(mkdtempSync(join(tmpdir(), 'ylplugin-version-')));
  try {
    const fake = join(work, 'mismatch.cjs');
    writeFileSync(fake, "exports.invoke = () => '0.0.0'; exports.open = () => ({});");
    const script = `const assert = require('node:assert/strict');
      const {Package} = require(${JSON.stringify(join(root, 'javascript/src/index.cjs'))});
      for (let i = 0; i < 2; i++) assert.throws(() => new Package('unused'), /does not match/);`;
    execFileSync(process.execPath, ['-e', script], {env: {...process.env, YLPLUGIN_NODE_PATH: fake}});
  } finally { rmSync(work, {recursive: true, force: true}); }
});

test('ESM/CJS native roundtrip, bigint permissions and deterministic builder', () => {
  const work = realpathSync(mkdtempSync(join(tmpdir(), 'ylplugin-node-')));
  try {
    assert.equal(createRequire(import.meta.url)('@younglionorganization/ylplugin').version, version);
    const p = new Package(fixture);
    try {
      assert.equal(readMetadata(fixture), p.metadata);
      assert.equal(createRequire(import.meta.url)('@younglionorganization/ylplugin').readMetadata(fixture), p.metadata);
      assert.throws(() => readMetadata(fixture, {metadata: 1}), code(4));
      const broken = readFileSync(fixture); broken[Number(broken.readBigUInt64LE(48))] ^= 128;
      writeFileSync(join(work, 'broken-toc'), broken);
      assert.equal(readMetadata(join(work, 'broken-toc')), p.metadata);
      assert.throws(() => new Package(join(work, 'broken-toc')));
      p.validate(); assert.equal(JSON.parse(p.read('catalog.json')).total, 42);
      assert.equal(p.targets[1].required_permissions.value, 9223372036854775807n);
      assert.deepEqual(p.permissionBytes(0, {optional: true}), Buffer.from([37, 8, 255, 0]));
      assert.equal(p.check(host).status, 'SUPPORTED');
      const analysis = {...host, id: 'xyz.example.analysis', permission_formats: ['bitmask'],
        permission_registries: {'xyz.example.analysis.bits': '1'}, grants: {analysis: p.targets[1].required_permissions}};
      assert.equal(p.check(analysis).status, 'SUPPORTED');
      analysis.grants.analysis = {...analysis.grants.analysis, value: 37};
      assert.equal(p.check(analysis).status, 'NEEDS_PERMISSION');
      assert.equal(p.readSlice('catalog.json', 0n, 1n).toString(), '{');
      assert.throws(() => p.readSlice('catalog.json', 2n ** 64n, 1), RangeError);
      assert.throws(() => p.readSlice('catalog.json', 2 ** 53, 1), RangeError);
      assert.throws(() => p.read('catalog.json', {cancel: () => true}), code(10));
      create(join(work, 'built'), manifest, [resource]);
      assert.deepEqual(readFileSync(join(work, 'built')), readFileSync(fixture));
      for (const patch of [{alignment: 2**32+8}, {alignment: 8.5}, {alignment: true},
          {compression: 0.5}, {compression: 2**32}, {extraction: -1}, {extraction: '1'},
          {unknown_field: 1}, {file: 3}]) {
        assert.throws(() => create(join(work, 'invalid-plan'), manifest, [{...resource, ...patch}]), code(3));
      }
      const unknown = new Package(join(root, 'tests/vectors/unsupported-profile.ylplugin'));
      try { assert.throws(() => unknown.targets, code(2)); } finally { unknown.close(); }
    } finally { p.close(); }
    assert.throws(() => p.inspect(), /closed/);
    assert.throws(() => new Package(fixture, {record: 1}), code(4));
    assert.throws(() => new Package(fixture + '\0suffix'), code(3));
  } finally { rmSync(work, {recursive: true, force: true}); }
});

test('encrypted/compressed resources, callback lifetime, signatures and extraction', () => {
  const work = realpathSync(mkdtempSync(join(tmpdir(), 'ylplugin-node-')));
  try {
    const key = randomBytes(32), keys = id => id === 'content' ? key : null;
    create(join(work, 'encrypted'), manifest, [{...resource, compression: 1, key_id: 'content'}], {keys});
    const p = new Package(join(work, 'encrypted'));
    try {
      assert.throws(() => p.read('catalog.json'), code(8));
      assert.throws(() => p.read('catalog.json', {keys: () => Buffer.alloc(32, 99)}), code(6));
      assert.throws(() => p.read('catalog.json', {keys: () => { throw new Error('provider failure'); }}), /provider failure/);
      assert.equal(JSON.parse(p.read('catalog.json', {keys: () => {
        assert.throws(() => p.close(), code(3)); return key;
      }})).total, 42);
      p.validate({keys});
      if (process.platform !== 'win32') {
        p.extract(join(work, 'extracted'), [], {keys});
        assert.equal(JSON.parse(readFileSync(join(work, 'extracted/catalog.json'))).total, 42);
      }
    } finally { p.close(); }
    const pair = generateKeyPairSync('ed25519');
    const pem = Buffer.from(pair.privateKey.export({format: 'pem', type: 'pkcs8'}));
    sign(join(work, 'encrypted'), join(work, 'signed'), 'publisher', pem);
    const pub = pair.publicKey.export({format: 'der', type: 'spki'}).subarray(-32);
    const signed = new Package(join(work, 'signed'));
    try {
      signed.verify(id => id === 'publisher' ? pub : null);
      assert.throws(() => signed.verify(() => null), code(7));
    } finally { signed.close(); pem.fill(0); }
  } finally { rmSync(work, {recursive: true, force: true}); }
});

test('host-supplied WebAssembly runtime explicitly executes the verified example', () => {
  const output = execFileSync(process.execPath, [join(root, 'examples/wasm/host.mjs'), join(root, 'examples/artifacts/wasm.ylplugin')], {encoding: 'utf8'});
  assert.equal(output.trim(), '42');
});

test('filesystem paths reject lone surrogates without opening a replacement filename', () => {
  const work = realpathSync(mkdtempSync(join(tmpdir(), 'ylplugin-unicode-')));
  try {
    writeFileSync(join(work, '\uFFFD.ylplugin'), readFileSync(fixture));
    for (const name of ['\uD800', '\uDC00', 'prefix\uD800suffix']) {
      assert.throws(() => new Package(join(work, name + '.ylplugin')), code(3));
    }
    for (const name of ['\uFFFD', 'Cavanşir-🦁']) {
      const filename = join(work, name + '.ylplugin');
      writeFileSync(filename, readFileSync(fixture));
      const plugin = new Package(filename);
      try { plugin.validate(); assert.equal(JSON.parse(plugin.read('catalog.json')).total, 42); }
      finally { plugin.close(); }
    }
    const input = join(work, '\uFFFD-input.json');
    const output = join(work, '🦁-built.ylplugin');
    writeFileSync(input, readFileSync(resource.file));
    create(output, manifest, [{...resource, file: input}]);
    const built = new Package(output);
    try { built.validate(); assert.equal(JSON.parse(built.read('catalog.json')).total, 42); }
    finally { built.close(); }
    assert.throws(() => new Package(join(work, '\uFFFD-missing.ylplugin')), code(5));
  } finally { rmSync(work, {recursive: true, force: true}); }
});

test('presentation assets through ESM and CommonJS', () => {
  const work = realpathSync(mkdtempSync(join(tmpdir(), 'ylplugin-preview-')));
  try {
    const bytes = Buffer.from('# Read me\n'), readme = join(work, 'README.md'), output = join(work, 'presented');
    writeFileSync(readme, bytes);
    create(output, manifest + "\n[extensions.\"xyz.younglion.ylplugin.presentation\"]\nversion = \"1.0\"\n[[extensions.\"xyz.younglion.ylplugin.presentation\".assets]]\nid = \"readme\"\nrole = \"readme\"\nresource = \"README.md\"\nmedia_type = \"text/markdown\"\nformat = \"markdown\"\nencoding = \"utf-8\"\noffset = 0\nlength = 0\nsha256 = \"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855\"\n", [resource, {path:'README.md',file:readme,media:'text/markdown',alignment:4096}]);
    const discovery = presentation(output);
    assert.equal(discovery.integrity_status, 'UNVERIFIED');
    assert.equal(discovery.catalog.assets[0].id, 'readme');
    assert.deepEqual(readPresentationAsset(output, 'readme'), bytes);
    const cjs = createRequire(import.meta.url)('@younglionorganization/ylplugin');
    assert.deepEqual(cjs.readPresentationAsset(output, 'readme'), bytes);
    const handle = new Presentation(output);
    try {
      assert.deepEqual(handle.catalog, discovery);
      assert.deepEqual(handle.read('readme'), bytes);
      assert.throws(() => handle.read('readme', {cancel: () => true}), code(10));
    } finally { handle.close(); }
    assert.throws(() => handle.read('readme'), /closed/);
    const pkg = new Package(output);
    try { pkg.checkPresentationToc(); } finally { pkg.close(); }
    assert.equal(presentation(fixture).catalog, null);
    assert.throws(() => readPresentationAsset(output, 'missing'), code(3));
    assert.throws(() => readPresentationAsset(output, 'readme', {}, {}, {cancel: () => true}), code(10));
    assert.throws(() => presentation(output, {}, {text:1}), code(4));
  } finally { rmSync(work, {recursive:true,force:true}); }
});


test('encryption suite discovery exposes all stable IDs', () => {
  const sdk = createRequire(import.meta.url)('@younglionorganization/ylplugin');
  const suites = sdk.encryptionSuites();
  assert.deepEqual(suites.map(s => s.id), Array.from({length:16}, (_, i) => i));
  assert.equal(suites[1].name, 'aes-256-gcm');
  assert.equal(suites[15].name, 'aes-256-gcm+chacha20-poly1305');
  assert.equal(suites[1].available, true);
});
