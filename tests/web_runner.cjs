'use strict';

const path = require('path');
const { pathToFileURL } = require('url');

async function main() {
  const target = process.argv[2];
  if (!target) {
    console.error('Usage: node web_runner.cjs <path-to-emscripten-es6-module.js>');
    process.exit(2);
  }
  const mod = await import(pathToFileURL(path.resolve(target)).href);
  let exitCode = null;
  let sawPassLine = false;
  await mod.default({
    noInitialRun: false,
    print(line) {
      console.log(line);
      if (typeof line === 'string' && line.includes('all passed')) {
        sawPassLine = true;
      }
    },
    printErr(line) {
      console.error(line);
    },
    onExit(code) {
      exitCode = code;
    },
  });
  if (exitCode !== null && exitCode !== 0) {
    process.exit(exitCode);
  }
  if (!sawPassLine) {
    console.error('Test runner did not observe expected test completion output.');
    process.exit(1);
  }
  process.exit(0);
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
