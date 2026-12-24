// Builds the C++ engine and puts it where Tauri expects its sidecar.
import { execFileSync } from 'node:child_process'
import { copyFileSync, existsSync, mkdirSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'

const gui = join(dirname(fileURLToPath(import.meta.url)), '..')
const root = join(gui, '..')
const build = join(root, 'build', 'gui-engine')
const exe = process.platform === 'win32' ? '.exe' : ''
const run = (command, args) => execFileSync(command, args, { stdio: 'inherit' })

run('cmake', [
  '-S', root, '-B', build,
  '-DBUILD_TESTS=OFF',
  '-DCMAKE_BUILD_TYPE=Release',
  // Static runtime: the installed app must not need the Visual C++ package
  '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded',
])
run('cmake', ['--build', build, '--config', 'Release', '--parallel'])

const target = /host: (\S+)/.exec(execFileSync('rustc', ['-vV'], { encoding: 'utf8' }))[1]
const built = [join(build, 'Release', `chess-verse${exe}`), join(build, `chess-verse${exe}`)].find(existsSync)
const binaries = join(gui, 'src-tauri', 'binaries')
mkdirSync(binaries, { recursive: true })
copyFileSync(built, join(binaries, `chess-verse-${target}${exe}`))
console.log(`Engine ready for ${target}`)
