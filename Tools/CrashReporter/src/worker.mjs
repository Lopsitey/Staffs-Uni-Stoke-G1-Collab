import { Buffer } from 'node:buffer';
import { inflateSync } from 'node:zlib';

const GITHUB_REPOSITORY = 'Lopsitey/Staffs-Uni-Stoke-G1-Collab';
const MAX_UPLOAD = 16 * 1024 * 1024;
const SESSION_LOG = 'stepstothestars-session-crash.log';
const SESSION_LOG_LIMIT = 8000;
const ENGINE_LOG_LIMIT = 20000;

export class UeCrashFormatError extends Error {}

class Cursor {
  constructor(buffer) {
    this.buffer = buffer;
    this.offset = 0;
  }

  take(length, name) {
    if (!Number.isInteger(length) || length < 0 || this.offset + length > this.buffer.length) {
      throw new UeCrashFormatError(`Truncated ${name}`);
    }
    const value = this.buffer.subarray(this.offset, this.offset + length);
    this.offset += length;
    return value;
  }

  int(name) {
    return this.take(4, name).readInt32LE();
  }

  string(name) {
    const length = this.int(`${name} length`);
    if (length < 0 || length > 4096) throw new UeCrashFormatError(`Invalid ${name} length`);
    const bytes = this.take(length, name);
    const nul = bytes.indexOf(0);
    return bytes.subarray(0, nul < 0 ? bytes.length : nul).toString('latin1');
  }
}

function decodeUeCrash(compressed) {
  let payload;
  try {
    payload = inflateSync(compressed, { maxOutputLength: 32 * 1024 * 1024 });
  } catch {
    throw new UeCrashFormatError('The upload is not a valid Unreal crash archive');
  }

  const cursor = new Cursor(payload);
  if (cursor.take(3, 'header').toString('ascii') !== 'CR1') {
    throw new UeCrashFormatError('Unsupported Unreal crash archive');
  }
  cursor.string('directory');
  cursor.string('archive');
  const declaredSize = cursor.int('archive size');
  const fileCount = cursor.int('file count');
  if (declaredSize !== payload.length || fileCount < 1 || fileCount > 32) {
    throw new UeCrashFormatError('Invalid Unreal crash archive header');
  }

  const files = new Map();
  for (let expected = 0; expected < fileCount; expected += 1) {
    if (cursor.int('file index') !== expected) throw new UeCrashFormatError('Invalid file index');
    const filename = cursor.string('filename');
    if (!filename || filename.includes('/') || filename.includes('\\')) {
      throw new UeCrashFormatError('Invalid filename');
    }
    const size = cursor.int('file size');
    if (size < 0 || size > 24 * 1024 * 1024) throw new UeCrashFormatError('Invalid file size');
    files.set(filename.toLowerCase(), Buffer.from(cursor.take(size, filename)));
  }
  if (cursor.offset !== payload.length) throw new UeCrashFormatError('Trailing archive data');
  return files;
}

function xmlValue(xml, name) {
  const escaped = name.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
  const match = new RegExp(`<${escaped}(?:\\s[^>]*)?>([\\s\\S]*?)<\\/${escaped}>`).exec(xml);
  if (!match) return '';
  return match[1]
    .replace(/^<!\[CDATA\[([\s\S]*)\]\]>$/, '$1')
    .replace(/&#x([0-9a-f]+);/gi, (_, value) => String.fromCodePoint(Number.parseInt(value, 16)))
    .replace(/&#([0-9]+);/g, (_, value) => String.fromCodePoint(Number.parseInt(value, 10)))
    .replace(/&lt;/g, '<').replace(/&gt;/g, '>')
    .replace(/&quot;/g, '"').replace(/&apos;/g, "'").replace(/&amp;/g, '&')
    .trim();
}

function plainText(value, limit) {
  let text = String(value ?? '')
    .replace(/\r\n?/g, '\n')
    .replace(/[\u0000-\u0008\u000b\u000c\u000e-\u001f\u007f]/g, '')
    .replace(/([A-Za-z]:[\\/])Users[\\/][^\\/\s]+/gi, '$1Users\\[redacted]')
    .replace(/\/(Users|home)\/[^/\s]+/g, '/$1/[redacted]')
    .replace(/\b[A-Z0-9._%+-]+@[A-Z0-9.-]+\.[A-Z]{2,}\b/gi, '[redacted-email]')
    .replace(/\b(?:github_pat_|gh[pousr]_)[A-Za-z0-9_]{16,}\b/g, '[redacted-token]')
    .replace(/\b(authorization|password|passwd|secret|token|api[_-]?key)\s*[:=]\s*[^\s,;]+/gi, '$1=[redacted]')
    .replace(/\b7656119\d{10}\b/g, '[redacted-steam-id]')
    .replace(/\b\d{1,3}(?:\.\d{1,3}){3}:\d{2,5}\b/g, '[redacted-address]')
    .replace(/\b(ip(?:[ _]?address)?\s*[:=]\s*)\d{1,3}(?:\.\d{1,3}){3}\b/gi, '$1[redacted-address]')
    .replace(/@/g, '@\u200b');
  if (text.length > limit) text = `${text.slice(0, limit)}\n…[truncated]`;
  return text;
}

function html(value, limit) {
  return plainText(value, limit)
    .replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
}

function logHtml(value, limit) {
  // Start on a whole line so redaction sees the full prefix of any credential or path.
  let start = Math.max(0, value.length - limit * 2);
  if (start > 0) {
    const newline = value.indexOf('\n', start);
    start = newline < 0 ? value.length : newline + 1;
  }
  const text = html(value.slice(start), Infinity);
  return text.length > limit ? `…[truncated]\n${text.slice(-limit)}` : text;
}

function readCrash(compressed) {
  const files = decodeUeCrash(compressed);
  const contextFile = files.get('crashcontext.runtime-xml');
  if (!contextFile) throw new UeCrashFormatError('CrashContext.runtime-xml is missing');

  const xml = contextFile.toString('utf8').replace(/^\uFEFF/, '');
  if (!xml.includes('<FGenericCrashContext>')) throw new UeCrashFormatError('Invalid crash context');
  return { files, xml };
}

function isEditorCrash(xml) {
  const mode = xmlValue(xml, 'EngineMode');
  return mode === 'Editor' || mode === 'Commandlet'
    || xmlValue(xml, 'PlatformName').endsWith('Editor')
    || xmlValue(xml, 'ExecutableName').startsWith('UnrealEditor');
}

function editorCrashReportingEnabled(env) {
  return String(env.REPORT_EDITOR_CRASHES ?? '').trim().toLowerCase() === 'true';
}

function gigabytes(value) {
  const bytes = Number(value);
  return Number.isFinite(bytes) && bytes > 0 ? `${(bytes / 1024 ** 3).toFixed(1)} GB` : '';
}

function withDetails(main, details) {
  const extra = details.filter(Boolean).join(', ');
  return extra ? `${main} (${extra})` : main;
}

function readLog(files, name) {
  const file = name && files.get(name);
  return file?.length ? file.toString('utf8') : '';
}

function hardwareDetails(xml, platform) {
  const cores = xmlValue(xml, 'Misc.NumberOfCores');
  const threads = xmlValue(xml, 'Misc.NumberOfCoresIncludingHyperthreads');
  const cpu = withDetails(xmlValue(xml, 'Misc.CPUBrand') || xmlValue(xml, 'CPUBrand') || 'Unknown',
    [cores && `${cores} cores`, threads && `${threads} threads`]);
  const rhi = xmlValue(xml, 'RHI.RHIName');
  const driver = xmlValue(xml, 'RHI.UserDriverVersion');
  const gpu = withDetails(xmlValue(xml, 'RHI.AdapterName') || xmlValue(xml, 'Misc.PrimaryGPUBrand') || 'Unknown',
    [rhi, driver && `driver ${driver}`]);
  const total = gigabytes(xmlValue(xml, 'MemoryStats.TotalPhysical'));
  const available = gigabytes(xmlValue(xml, 'MemoryStats.AvailablePhysical'));
  const ram = total ? withDetails(total, [available && `${available} available`]) : 'Unknown';
  const os = xmlValue(xml, 'Misc.OSVersionMajor') || xmlValue(xml, 'PlatformFullName') || platform;

  return [
    `OS: ${html(os, 120)}`,
    `CPU: ${html(cpu, 150)}`,
    `GPU: ${html(gpu, 150)}`,
    `RAM: ${html(ram, 100)}`,
  ].join('\n');
}

function storageLocation(xml, gameData, { game, configuration, editor }) {
  const platform = xmlValue(xml, 'PlatformNameIni') || xmlValue(xml, 'PlatformName');
  const project = /^[A-Za-z0-9_]+$/.test(game) ? game : 'G1Collab';
  const crashId = xmlValue(xml, 'CrashGUID');
  const folder = /^UECC-[A-Za-z0-9_-]+$/.test(crashId) ? crashId : '<crash folder>';
  const kind = xmlValue(gameData, 'STTS.SavedLocation')
    || (editor ? 'ProjectDir' : configuration === 'Shipping' ? 'UserDir' : 'ProjectDir');

  let base;
  if (!platform.startsWith('Windows')) base = `<${project} user data on the player's device>`;
  else if (editor) base = '<project folder>';
  else if (kind === 'UserDir') base = `%LOCALAPPDATA%\\${project}`;
  else if (kind === 'ProjectDir') base = `<game install folder>\\${project}`;
  else base = '<custom user data folder>';

  const sep = platform.startsWith('Windows') ? '\\' : '/';
  return [
    `Crash report and minidump: ${[base, 'Saved', 'Crashes', folder].join(sep)}`,
    `Logs: ${[base, 'Saved', 'Logs'].join(sep)}`,
    'The full crash files stay on the player\'s device. Ask the player for them if more detail is needed.',
  ].join('\n');
}

export function issueFromCrash(compressed) {
  return formatIssue(readCrash(compressed));
}

function formatIssue({ files, xml }) {
  const gameData = /<GameData>([\s\S]*?)<\/GameData>/.exec(xml)?.[1] ?? '';
  const error = xmlValue(xml, 'ErrorMessage') || 'No error message captured';
  const comment = xmlValue(xml, 'UserDescription') || 'No player comment supplied';
  const stack = xmlValue(xml, 'CallStack') || xmlValue(xml, 'PCallStack') || 'No call stack captured';
  const game = xmlValue(xml, 'GameName').replace(/^UE-/, '') || 'StepsToTheStars';
  const platform = xmlValue(xml, 'PlatformName') || xmlValue(xml, 'PlatformFullName') || 'Unknown';
  const version = xmlValue(xml, 'EngineVersion') || 'Unknown';
  const configuration = xmlValue(xml, 'BuildConfiguration') || 'Unknown';
  const gameVersion = xmlValue(gameData, 'STTS.GameVersion');
  const editor = isEditorCrash(xml);
  const summary = plainText(error.split('\n').find(Boolean), 120);

  const sessionLog = readLog(files, SESSION_LOG);
  const sessionText = sessionLog
    ? logHtml(sessionLog, SESSION_LOG_LIMIT)
    : 'No session log was included. The player may have unticked the log file option, or the build predates session logging.';

  const engineLogName = [...files.keys()].find((name) => name.endsWith('.log') && !name.startsWith('stepstothestars-session'));
  const engineLog = readLog(files, engineLogName);
  const releaseBuild = configuration === 'Shipping' || configuration === 'Test' || configuration === 'Unknown';
  const engineSection = releaseBuild
    ? ['', '### Sanitised log',
      '<pre>The full engine log is not posted from live builds because it can contain personal information.</pre>']
    : ['', '### Sanitised log (last 20,000 characters)',
      `<pre>${engineLog ? logHtml(engineLog, ENGINE_LOG_LIMIT) : 'No engine log was included. The player may have unticked the log file option.'}</pre>`];

  // Unreal often leaves SecondsSinceStart at 0, so prefer the session start time (100 ns ticks).
  const startTicks = Number(xmlValue(gameData, 'STTS.StartTicks'));
  const crashTicks = Number(xmlValue(xml, 'TimeOfCrash'));
  const reportedSeconds = xmlValue(xml, 'SecondsSinceStart');
  const seconds = startTicks > 0 && crashTicks >= startTicks
    ? String(Math.round((crashTicks - startTicks) / 1e7))
    : Number(reportedSeconds) > 0 ? reportedSeconds : '';
  const state = [
    `Chapter: ${html(xmlValue(gameData, 'STTS.Chapter') || 'Unknown', 128)}`,
    `Map: ${html(xmlValue(gameData, 'STTS.Map') || 'Unknown', 128)}`,
    `Level: ${html(xmlValue(gameData, 'STTS.Level') || 'Unknown', 128)}`,
    `Time since start: ${html(seconds ? `${seconds}s` : 'Unknown', 40)}`,
  ].join('\n');

  const build = [
    `Game: ${html(game, 100)}`,
    `Platform: ${html(platform, 100)}`,
    `Configuration: ${html(configuration, 40)}`,
    `Engine: ${html(version, 100)}`,
    ...(gameVersion ? [`Version: ${html(gameVersion, 40)}`] : []),
    `Mode: ${html(xmlValue(xml, 'EngineMode') || (editor ? 'Editor' : 'Game'), 40)}`,
  ].join('\n');

  return {
    title: `[Crash] ${summary}`,
    body: [
      'Automatically submitted by Unreal CrashReportClient after the player pressed Send.',
      '', '### Player comment', `<pre>${html(comment, 2000)}</pre>`,
      '', '### Error', `<pre>${html(error, 4000)}</pre>`,
      '', '### Call stack', `<pre>${html(stack, 12000)}</pre>`,
      '', '### Build',
      `<pre>${build}</pre>`,
      '', '### Game state', `<pre>${state}</pre>`,
      '', '### System', `<pre>${hardwareDetails(xml, platform)}</pre>`,
      '', '### Session log', `<pre>${sessionText}</pre>`,
      ...engineSection,
      '', '### Local storage location',
      `<pre>${html(storageLocation(xml, gameData, { game, configuration, editor }), 1000)}</pre>`,
    ].join('\n'),
  };
}

export async function createCrashIssue(compressed, token, fetchImpl = fetch, { reportEditorCrashes = false } = {}) {
  const crash = readCrash(compressed);
  if (!reportEditorCrashes && isEditorCrash(crash.xml)) return null;
  const issue = formatIssue(crash);
  const response = await fetchImpl(`https://api.github.com/repos/${GITHUB_REPOSITORY}/issues`, {
    method: 'POST',
    headers: {
      Accept: 'application/vnd.github+json',
      Authorization: `Bearer ${token}`,
      'Content-Type': 'application/json',
      'User-Agent': 'stts-crash-reporter',
      'X-GitHub-Api-Version': '2022-11-28',
    },
    body: JSON.stringify({ ...issue, labels: ['player-crash'] }),
    signal: AbortSignal.timeout(10_000),
  });
  if (!response.ok) throw new Error(`GitHub rejected the issue (${response.status})`);
  return response.json();
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (request.method === 'GET' && url.pathname === '/healthz') return new Response('ok');
    if (request.method !== 'POST' || url.pathname !== '/v1/crashes') {
      return new Response('not found', { status: 404 });
    }
    try {
      const declaredLength = Number(request.headers.get('content-length') || 0);
      if (declaredLength > MAX_UPLOAD) throw new UeCrashFormatError('Crash upload is too large');
      const compressed = Buffer.from(await request.arrayBuffer());
      if (compressed.length > MAX_UPLOAD) throw new UeCrashFormatError('Crash upload is too large');
      const created = await createCrashIssue(compressed, env.GITHUB_TOKEN, (...args) => fetch(...args),
        { reportEditorCrashes: editorCrashReportingEnabled(env) });
      if (!created) return Response.json({ skipped: 'Editor crash reporting is disabled' });
      return Response.json({ issue: created.html_url });
    } catch (error) {
      const clientError = error instanceof UeCrashFormatError;
      console.error(error.message);
      return new Response(clientError ? error.message : 'issue creation failed', {
        status: clientError ? 400 : 502,
      });
    }
  },
};
