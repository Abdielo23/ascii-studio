import { spawnSync } from 'node:child_process'
import { tmpdir } from 'node:os'
import { resolve } from 'node:path'

const cache = process.platform === 'darwin'
  ? '/private/tmp/ascii-studio-emscripten-cache'
  : resolve(tmpdir(), 'ascii-studio-emscripten-cache')
const env = { ...process.env, EM_CACHE: cache }

const configure = spawnSync('emcmake', [
  'cmake', '-S', 'engine', '-B', 'engine/build', '-DCMAKE_BUILD_TYPE=Release',
], { stdio: 'inherit', env })
if (configure.status !== 0) process.exit(configure.status ?? 1)

const build = spawnSync('cmake', ['--build', 'engine/build', '--target', 'ascii_engine'], {
  stdio: 'inherit',
  env,
})
process.exit(build.status ?? 1)
