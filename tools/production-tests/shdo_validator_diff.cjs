#!/usr/bin/env node
/* Differential test: the standalone .shdo validator (website repo) must never
 * disagree with the real P4 compiler (shdoCompile) on the error/no-error
 * verdict for the same file (audit §11.3, §11.4).
 *
 * Usage:
 *   node tools/production-tests/shdo_validator_diff.cjs
 *       [--validator <path/to/website/tools/shdo-validator/cli.cjs>]
 *       [--expect <expectations.json>] [file.shdo ...]
 *
 * With no files given it runs over the whole corpus: examples/productions/,
 * tools/production-tests/fixtures/*.shdo (including the studio-phase3 and
 * studio-phase3-segments subdirectories).
 *
 * The validator CLI is found via --validator, $SHDO_VALIDATOR_CLI, or the
 * website checkout CI places next to this repo
 * (../showduino.com/tools/shdo-validator/cli.cjs). If no CLI is found the
 * script prints a skip note and exits 0 — the firmware host suite must not
 * fail on a machine with no website checkout.
 *
 * Contract per file (the 48 KiB persist-path gate is NOT in shdoCompile, so
 * the script applies it from the file size, exactly as the deploy session
 * does):
 *   compilerRefuses = shdo_compile_cli exits 1
 *   fileTooBig     = file bytes > 49152
 *   validatorErrors = the validator reports >= 1 error
 *   agree = validatorErrors === (compilerRefuses || fileTooBig)
 * For files the compiler accepts AND that fit, the compiled cue counts must
 * also match exactly (validator's simulated cue list vs shdo_compile_cli).
 * --expect pins the known verdicts (basename -> "clean"|"warnings"|"error")
 * so CI fails on NEW disagreements, not on already-known ones.
 *
 * Exit: 0 when every file agrees and every expectation matches; 1 otherwise.
 */
'use strict';

const fs = require('fs');
const path = require('path');
const os = require('os');
const { spawnSync, execFileSync } = require('child_process');

const HERE = __dirname;
const REPO = path.resolve(HERE, '..', '..');
const COMPILE_CLI_SRC = path.join(HERE, 'shdo_compile_cli.cpp');
const COMPILE_CLI_BIN = path.join(HERE, 'shdo_compile_cli');
const FILE_BYTES_MAX = 49152;

function findValidatorCli(explicit) {
  const candidates = [];
  if (explicit) candidates.push(explicit);
  if (process.env.SHDO_VALIDATOR_CLI) candidates.push(process.env.SHDO_VALIDATOR_CLI);
  candidates.push(path.join(REPO, '..', 'showduino.com', 'tools', 'shdo-validator', 'cli.cjs'));
  candidates.push(path.join(REPO, '..', 'ws-validator-website', 'tools', 'shdo-validator', 'cli.cjs'));
  for (const candidate of candidates) {
    if (candidate && fs.existsSync(candidate)) return candidate;
  }
  return null;
}

function buildCompileCli() {
  if (fs.existsSync(COMPILE_CLI_BIN)) return COMPILE_CLI_BIN;
  const out = path.join(os.tmpdir(), 'shdo_compile_cli-' + process.pid);
  const result = spawnSync('g++', ['-std=c++17', '-Wall', '-Wextra', '-I', path.join(REPO, 'protocol'),
    '-o', out, COMPILE_CLI_SRC], { encoding: 'utf8' });
  if (result.status !== 0) {
    console.error('Cannot build shdo_compile_cli:\n' + (result.stderr || ''));
    process.exit(2);
  }
  return out;
}

function defaultCorpus() {
  const files = [];
  const addDir = (dir, recursive) => {
    if (!fs.existsSync(dir)) return;
    for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
      const full = path.join(dir, entry.name);
      if (entry.isFile() && entry.name.endsWith('.shdo')) files.push(full);
      else if (recursive && entry.isDirectory()) addDir(full, true);
    }
  };
  addDir(path.join(REPO, 'examples', 'productions'), false);
  addDir(path.join(HERE, 'fixtures'), true);
  return files.sort();
}

function runValidator(cli, files) {
  // --no-cues keeps the JSON small (the summary still carries the cue
  // count, which is all the differential contract needs).
  const result = spawnSync(process.execPath, [cli, '--json', '--no-cues', ...files],
    { encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
  if (result.error) {
    console.error('Cannot run the validator CLI: ' + result.error.message);
    process.exit(2);
  }
  // The CLI exits 2 when any file has errors; its JSON still lists them all.
  try {
    return JSON.parse(result.stdout);
  } catch (e) {
    console.error('The validator CLI did not return JSON:\n' + result.stdout + '\n' + result.stderr);
    process.exit(2);
  }
}

function runCompiler(bin, file) {
  const result = spawnSync(bin, [file], { encoding: 'utf8' });
  const line = (result.stdout || '').trim().split('\n')[0] || '';
  const parts = line.split(/\s+/);
  if (parts[0] === 'OK') {
    return { refuses: false, cues: Number(parts[1]), bytes: Number(parts[2]), status: 'OK' };
  }
  return {
    refuses: true,
    cues: Number(parts[2]) || 0,
    bytes: Number(parts[3]) || 0,
    status: parts[1] || ('exit-' + result.status)
  };
}

function main(argv) {
  let validatorCli = null;
  let expectPath = null;
  const files = [];
  for (let i = 0; i < argv.length; i += 1) {
    if (argv[i] === '--validator') { validatorCli = argv[i + 1]; i += 1; }
    else if (argv[i] === '--expect') { expectPath = argv[i + 1]; i += 1; }
    else if (argv[i] === '--help' || argv[i] === '-h') {
      console.log('Usage: node tools/production-tests/shdo_validator_diff.cjs [--validator <cli.cjs>] [--expect <expectations.json>] [file.shdo ...]');
      return 0;
    } else {
      files.push(argv[i]);
    }
  }

  const cli = findValidatorCli(validatorCli);
  if (!cli) {
    console.log('shdo_validator_diff: SKIP — no validator CLI found. Set SHDO_VALIDATOR_CLI or check out the website repo next to this one.');
    console.log('(In CI the website repo is checked out at tools/shdo-validator; see .github/workflows/shdo-host-tests.yml.)');
    return 0;
  }

  let expectations = null;
  if (expectPath) {
    expectations = JSON.parse(fs.readFileSync(expectPath, 'utf8'));
  }

  const corpus = files.length ? files : defaultCorpus();
  if (!corpus.length) {
    console.error('shdo_validator_diff: no .shdo files found.');
    return 2;
  }
  const compileBin = buildCompileCli();
  const validated = runValidator(cli, corpus);
  const byFile = new Map(validated.map((r) => [path.resolve(r.file), r]));

  let failures = 0;
  let checked = 0;
  for (const file of corpus) {
    const abs = path.resolve(file);
    const result = byFile.get(abs);
    if (!result) {
      console.log('MISSING ' + file + ': the validator returned no result for this file.');
      failures += 1;
      continue;
    }
    const compiled = runCompiler(compileBin, file);
    const fileBytes = fs.statSync(file).size;
    const tooBig = fileBytes > FILE_BYTES_MAX;
    const validatorErrors = result.errors.length > 0;
    const expectedRefusal = compiled.refuses || tooBig;
    // A file with errors has verdict 'error' regardless of warnings.
    const verdictFixed = validatorErrors ? 'error' : (result.warnings.length > 0 ? 'warnings' : 'clean');
    checked += 1;

    const problems = [];
    if (validatorErrors !== expectedRefusal) {
      problems.push('verdict mismatch: validator ' + (validatorErrors ? 'refuses' : 'accepts') +
        ' but the compiler ' + (compiled.refuses ? 'refuses (' + compiled.status + ')' : 'accepts') +
        (tooBig ? ' and the file is ' + fileBytes + ' bytes (> 48 KiB)' : '') +
        (validatorErrors ? ' — validator errors: ' + result.errors.map((e) => e.rule + ': ' + e.message).join(' | ') : ''));
    }
    if (!compiled.refuses && !tooBig && result.summary.cues !== compiled.cues) {
      problems.push('cue count mismatch: validator simulates ' + result.summary.cues +
        ' cues, the compiler emits ' + compiled.cues);
    }
    if (expectations) {
      const expected = expectations[path.basename(file)];
      if (expected !== undefined && expected !== verdictFixed) {
        problems.push('expectation mismatch: validator says ' + verdictFixed + ', expected ' + expected);
      }
    }

    if (problems.length) {
      failures += 1;
      console.log('FAIL ' + file + ' (compiler: ' + (compiled.refuses ? compiled.status : 'OK ' + compiled.cues + ' cues') +
        ', validator: ' + verdictFixed + ', ' + fileBytes + ' bytes)');
      problems.forEach((p) => console.log('  ' + p));
    } else {
      console.log('OK   ' + file + ' (compiler: ' + (compiled.refuses ? compiled.status : 'OK ' + compiled.cues + ' cues') +
        ', validator: ' + verdictFixed + (tooBig ? ', ' + fileBytes + ' bytes > 48 KiB' : '') + ')');
    }
  }

  console.log('shdo_validator_diff: ' + checked + ' files checked, ' + failures + ' disagreement(s).');
  return failures ? 1 : 0;
}

if (require.main === module) {
  process.exit(main(process.argv.slice(2)));
}
