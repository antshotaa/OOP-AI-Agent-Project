import assert from 'node:assert/strict';
import { execFile } from 'node:child_process';
import { once } from 'node:events';
import { mkdtemp, readFile, readdir, rm, writeFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { promisify } from 'node:util';

const run = promisify(execFile);
const executable = resolve(process.argv[2]);
const scratch = await mkdtemp(join(tmpdir(), 'oop-http-test-'));
const image = 'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMB/ax+jlcAAAAASUVORK5CYII=';
const imagePath = join(scratch, 'pixel.png');
const output = join(scratch, 'runs');
let toolRound = 0;
let handlerError;

const server = createServer(async (request, response) => {
  try {
    const url = new URL(request.url, 'http://127.0.0.1');
    response.setHeader('Content-Type', 'application/json');
    if (url.pathname === '/search') {
      assert.equal(request.method, 'GET');
      assert.equal(url.searchParams.get('format'), 'json');
      assert.equal(url.searchParams.get('q'), 'C++ & SQLite');
      response.end(JSON.stringify({
        results: [{ title: 'SQLite', url: 'https://sqlite.org/', content: 'Reference fixture' }],
      }));
      return;
    }

    assert.equal(request.method, 'POST');
    assert.equal(url.pathname, '/api/chat');
    const chunks = [];
    for await (const chunk of request) chunks.push(chunk);
    const body = JSON.parse(Buffer.concat(chunks));
    const user = body.messages.find((message) => message.role === 'user');
    if (user.content === 'Malformed response') {
      response.end('{');
      return;
    }
    if (user.content === 'HTTP failure') {
      response.statusCode = 503;
      response.end(JSON.stringify({ error: 'fixture unavailable' }));
      return;
    }
    assert.equal(body.model, 'http-contract');
    assert.equal(body.stream, false);
    assert.equal(body.options.num_predict, 128);
    assert.equal(body.options.temperature, 0.25);
    assert.deepEqual(user.images, [image]);
    assert(body.tools.some((tool) => tool.function.name === 'web_search'));
    const last = body.messages.at(-1);
    const message = { role: 'assistant', content: '' };
    if (last.role === 'user') {
      message.tool_calls = [{ function: { name: 'web_search', arguments: { query: 'C++ & SQLite' } } }];
    } else {
      assert.equal(last.tool_name, 'web_search');
      assert.equal(JSON.parse(last.content).results[0].url, 'https://sqlite.org/');
      message.content = 'Search fixture received';
      toolRound += 1;
    }
    response.end(JSON.stringify({ message, done: true, eval_count: 5, prompt_eval_count: 9 }));
  } catch (error) {
    handlerError = error;
    response.statusCode = 500;
    response.end(JSON.stringify({ error: 'HTTP contract failed' }));
  }
});

try {
  await writeFile(imagePath, Buffer.from(image, 'base64'));
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  const base = 'http://127.0.0.1:' + server.address().port;
  const options = {
    timeout: 15000,
    env: {
      ...process.env, OLLAMA_BASE_URL: base, OLLAMA_MODEL: 'http-contract',
      OLLAMA_TEMPERATURE: '0.25', OLLAMA_MAX_TOKENS: '128', OLLAMA_TIMEOUT_SECONDS: '5',
      SEARXNG_BASE_URL: base, AGENT_OUTPUT: output, AGENT_WORKSPACE: join(scratch, 'workspace'),
      AGENT_ASSETS: '.', AGENT_TOOL_ALLOW: '', AGENT_TOOL_DENY: '',
    },
  };
  const result = await run(executable, ['--prompt', 'Check the search fixture', '--image', imagePath], options);
  assert.match(result.stdout, /Search fixture received/);
  assert.equal(toolRound, 1);
  const [chatDir] = await readdir(output);
  const trace = JSON.parse(await readFile(join(output, chatDir, 'trajectory_chat.json')));
  assert.equal(trace.total_tokens, 28);
  assert.equal(trace.steps[0].action.type, 'tool_calls');
  await assert.rejects(run(executable, ['--prompt', 'Malformed response'], options),
    (error) => error.code === 1 && error.stdout.includes('Malformed Ollama JSON response'));
  await assert.rejects(run(executable, ['--prompt', 'HTTP failure'], options),
    (error) => error.code === 1 && error.stdout.includes('Ollama HTTP 503: fixture unavailable'));
  if (handlerError) throw handlerError;
} catch (error) {
  throw handlerError ?? error;
} finally {
  server.close();
  await rm(scratch, { recursive: true, force: true });
}
