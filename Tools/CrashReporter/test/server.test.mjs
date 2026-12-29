import assert from 'node:assert/strict';
import test from 'node:test';
import { deflateSync } from 'node:zlib';
import worker, { createCrashIssue, issueFromCrash } from '../src/worker.mjs';

function int(value) {
  const data = Buffer.alloc(4);
  data.writeInt32LE(value);
  return data;
}

function string(value) {
  const encoded = Buffer.from(value, 'latin1');
  const size = Math.max(encoded.length + 1, 260);
  return Buffer.concat([int(size), encoded, Buffer.alloc(size - encoded.length)]);
}

function crashArchive(files) {
  const entries = [...files].map(([name, data], index) =>
    Buffer.concat([int(index), string(name), int(data.length), data]));
  const directory = 'UECC-test';
  const prefixSize = 3 + string(directory).length + string(`${directory}.uecrash`).length + 8;
  const size = prefixSize + entries.reduce((sum, entry) => sum + entry.length, 0);
  return deflateSync(Buffer.concat([
    Buffer.from('CR1'), string(directory), string(`${directory}.uecrash`),
    int(size), int(entries.length), ...entries,
  ]));
}

function crashContext(overrides = {}) {
  const fields = {
    CrashGUID: 'UECC-Windows-0123456789ABCDEF0123456789ABCDEF_0000',
    GameName: 'UE-G1Collab',
    ExecutableName: 'StepsToTheStars-Win64-Shipping',
    PlatformName: 'Windows',
    PlatformNameIni: 'Windows',
    EngineMode: 'Game',
    BuildConfiguration: 'Shipping',
    EngineVersion: '5.6.1-44394996+++UE5+Release-5.6',
    SecondsSinceStart: '120',
    UserDescription: 'Please help @maintainer &amp; thanks',
    ErrorMessage: 'Unhandled Exception: EXCEPTION_ACCESS_VIOLATION',
    CallStack: 'StepsToTheStars_Win64_Shipping!UChapterControlWorldSubsystem::LoadLevel()',
    'Misc.OSVersionMajor': 'Windows 11 (24H2) [10.0.26100.1]',
    'Misc.CPUBrand': 'AMD Ryzen 7 7700X',
    'Misc.NumberOfCores': '8',
    'Misc.NumberOfCoresIncludingHyperthreads': '16',
    'Misc.PrimaryGPUBrand': 'NVIDIA GeForce RTX 4070',
    'MemoryStats.TotalPhysical': '34282835968',
    'MemoryStats.AvailablePhysical': '17141417984',
    ...overrides,
  };
  const runtime = Object.entries(fields).map(([key, value]) => `<${key}>${value}</${key}>`).join('\n');
  return Buffer.from(`<FGenericCrashContext>
<RuntimeProperties>
${runtime}
</RuntimeProperties>
<EngineData>
<RHI.RHIName>D3D12</RHI.RHIName>
<RHI.UserDriverVersion>560.81</RHI.UserDriverVersion>
</EngineData>
<GameData>
<STTS.GameVersion>1.1.0.0</STTS.GameVersion>
<STTS.Chapter>Cave</STTS.Chapter>
<STTS.Map>CavePersistant</STTS.Map>
<STTS.Level>Cave_2_2</STTS.Level>
</GameData>
</FGenericCrashContext>`);
}

const sessionLog = Buffer.from('[2026.12.29-01.00.00:000] LogChapter: Chapter set to Cave\nplayer@example.com');
const engineLog = Buffer.from('EngineLogMarker C:\\Users\\Player\\Saved token=github_pat_not-a-real-token-1234567890 player@example.com 76561198000000000 192.168.0.10:7777');

function report(overrides = {}, { session = true, engine = true } = {}) {
  const files = new Map([['CrashContext.runtime-xml', crashContext(overrides)]]);
  if (session) files.set('StepsToTheStars-Session-Crash.log', sessionLog);
  if (engine) files.set('G1Collab.log', engineLog);
  return crashArchive(files);
}

const development = { BuildConfiguration: 'Development', ExecutableName: 'StepsToTheStars' };
const editor = {
  ...development, EngineMode: 'Editor', PlatformName: 'WindowsEditor', ExecutableName: 'UnrealEditor',
};

function mockGitHub() {
  const requests = [];
  const fetchImpl = async (url, options) => {
    requests.push({ url, options });
    return { ok: true, json: async () => ({ html_url: 'https://github.test/issues/1' }) };
  };
  return { requests, fetchImpl };
}

test('turns Unreal comment, error, stack and log into safe issue text', () => {
  const issue = issueFromCrash(report(development));
  assert.equal(issue.title, '[Crash] Unhandled Exception: EXCEPTION_ACCESS_VIOLATION');
  assert.ok(issue.body.startsWith('Automatically submitted by Unreal CrashReportClient after the player pressed Send.\n'));
  assert.match(issue.body, /Please help @\u200bmaintainer &amp; thanks/);
  assert.match(issue.body, /UChapterControlWorldSubsystem::LoadLevel\(\)/);
  assert.match(issue.body, /### Sanitised log \(last 20,000 characters\)/);
  assert.match(issue.body, /EngineLogMarker/);
  assert.match(issue.body, /Users\\\[redacted\]/);
  assert.match(issue.body, /token=\[redacted\]/);
  assert.match(issue.body, /\[redacted-email\]/);
  assert.match(issue.body, /\[redacted-steam-id\] \[redacted-address\]/);
  assert.doesNotMatch(issue.body, /player@example.com|github_pat_not-a-real-token|76561198000000000|192\.168\.0\.10/);
});

test('adds game state, system details and the session log', () => {
  const { body } = issueFromCrash(report());
  assert.match(body, /Version: 1\.1\.0\.0/);
  assert.match(body, /Chapter: Cave\nMap: CavePersistant\nLevel: Cave_2_2\nTime since start: 120s/);
  assert.match(body, /OS: Windows 11 \(24H2\)/);
  assert.match(body, /CPU: AMD Ryzen 7 7700X \(8 cores, 16 threads\)/);
  assert.match(body, /GPU: NVIDIA GeForce RTX 4070 \(D3D12, driver 560\.81\)/);
  assert.match(body, /RAM: 31\.9 GB \(16\.0 GB available\)/);
  assert.match(body, /### Session log\n<pre>\[2026\.12\.29-01\.00\.00:000\] LogChapter: Chapter set to Cave\n\[redacted-email\]<\/pre>/);
});

test('measures time since start from the session start', () => {
  const xml = crashContext({ SecondsSinceStart: '0', TimeOfCrash: '639341827733430000' }).toString()
    .replace('<GameData>', '<GameData><STTS.StartTicks>639341827233430000</STTS.StartTicks>');
  const { body } = issueFromCrash(crashArchive(new Map([['CrashContext.runtime-xml', Buffer.from(xml)]])));
  assert.match(body, /Time since start: 50s/);
  assert.match(issueFromCrash(report({ SecondsSinceStart: '0' })).body, /Time since start: Unknown/);
});

test('redacts credentials that straddle the log truncation point', () => {
  const secret = 'A'.repeat(40);
  const log = `${'line\n'.repeat(4000)}token=${secret} ${'x'.repeat(7970)}\n`;
  const { body } = issueFromCrash(crashArchive(new Map([
    ['CrashContext.runtime-xml', crashContext()],
    ['StepsToTheStars-Session-Crash.log', Buffer.from(log)],
  ])));
  assert.doesNotMatch(body, /AAAA/);
});

test('withholds the engine log from Shipping builds and gives the local storage location', () => {
  const { body } = issueFromCrash(report());
  assert.doesNotMatch(body, /EngineLogMarker/);
  assert.match(body, /The full engine log is not posted from live builds because it can contain personal information\./);
  assert.ok(body.includes('%LOCALAPPDATA%\\G1Collab\\Saved\\Crashes\\UECC-Windows-0123456789ABCDEF0123456789ABCDEF_0000'));
  assert.ok(body.includes('%LOCALAPPDATA%\\G1Collab\\Saved\\Logs'));
});

test('explains missing logs and locates Development files in the install folder', () => {
  const { body } = issueFromCrash(report(development, { session: false, engine: false }));
  assert.match(body, /No session log was included/);
  assert.match(body, /No engine log was included/);
  assert.ok(body.includes('&lt;game install folder&gt;\\G1Collab\\Saved\\Logs'));
});

test('posts one issue with the supplied server-side token', async () => {
  const { requests, fetchImpl } = mockGitHub();
  const result = await createCrashIssue(report(), 'secret-token', fetchImpl);
  assert.equal(result.html_url, 'https://github.test/issues/1');
  const [request] = requests;
  assert.equal(request.url, 'https://api.github.com/repos/Lopsitey/Staffs-Uni-Stoke-G1-Collab/issues');
  assert.equal(request.options.headers.Authorization, 'Bearer secret-token');
  assert.equal(JSON.parse(request.options.body).labels[0], 'player-crash');
});

test('reports editor crashes only when REPORT_EDITOR_CRASHES is enabled', async (t) => {
  const { requests, fetchImpl } = mockGitHub();
  t.mock.method(globalThis, 'fetch', fetchImpl);
  const send = (env) => worker.fetch(
    new Request('https://crash.test/v1/crashes', { method: 'POST', body: report(editor) }),
    { GITHUB_TOKEN: 'secret-token', ...env });

  for (const env of [{}, { REPORT_EDITOR_CRASHES: 'false' }]) {
    const response = await send(env);
    assert.equal(response.status, 200);
    assert.deepEqual(await response.json(), { skipped: 'Editor crash reporting is disabled' });
  }
  assert.equal(requests.length, 0);

  const response = await send({ REPORT_EDITOR_CRASHES: 'true' });
  assert.deepEqual(await response.json(), { issue: 'https://github.test/issues/1' });
  assert.equal(requests.length, 1);
  assert.match(JSON.parse(requests[0].options.body).body, /&lt;project folder&gt;\\Saved\\Crashes/);
});

test('rejects anything that is not an Unreal CR1 archive', () => {
  assert.throws(() => issueFromCrash(Buffer.from('plain text')), /valid Unreal crash archive/);
});
