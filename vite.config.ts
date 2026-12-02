import { defineConfig } from 'vite'
import react from '@vitejs/plugin-react'
import { readFileSync, statSync } from 'node:fs'
import { join } from 'node:path'

// The requested track is served only by the local development server. It is
// read from Downloads at runtime and is never copied into public/ or dist/.
function localAudio() {
  return {
    name: 'local-audio-dev-only',
    configureServer(server: import('vite').ViteDevServer) {
      server.middlewares.use('/__local_audio__', (_request, response) => {
        const file = join(process.env.HOME || '', 'Downloads', 'weird-fishes.mp3')
        try {
          response.statusCode = 200
          response.setHeader('Content-Type', 'audio/mpeg')
          response.setHeader('Content-Length', statSync(file).size)
          response.setHeader('Cache-Control', 'no-store')
          response.end(readFileSync(file))
        } catch {
          response.statusCode = 404
          response.end('Local audio file is unavailable')
        }
      })
    },
  }
}

export default defineConfig(({ command }) => ({
  plugins: [react(), localAudio()],
  // Vite's dev server stays at /; the project Pages site is served below this
  // repository path, so production assets must retain the same prefix.
  base: command === 'serve' ? '/' : '/ascii-studio/',
}))
