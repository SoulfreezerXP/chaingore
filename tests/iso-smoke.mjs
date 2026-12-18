import assert from 'node:assert/strict';
import { chromium } from 'playwright';
import { PNG } from 'pngjs';

const browser = await chromium.launch({
  headless: true,
  args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader']
});
try {
  const page = await browser.newPage({ viewport: { width: 1100, height: 840 } });
  const errors = [];
  page.on('pageerror', error => errors.push(String(error)));
  page.on('console', message => {
    if (message.type() === 'error') errors.push(message.text());
  });
  const response = await page.goto('http://127.0.0.1:8765/index.html');
  assert(response?.ok(), 'Game page must load');
  await page.waitForFunction(() => window.isoState, undefined, { timeout: 60000 });
  const bounds = await page.locator('#canvas').boundingBox({ timeout: 30000 });
  assert(bounds && bounds.width > 0 && bounds.height > 0, 'Canvas must be visible');
  const shot = PNG.sync.read(await page.screenshot({ clip: bounds, timeout: 60000 }));
  let lit = 0;
  for (let i = 0; i < shot.data.length; i += 4) {
    if (shot.data[i] + shot.data[i + 1] + shot.data[i + 2] > 120) ++lit;
  }
  assert(lit > shot.width * shot.height * 0.05, 'Scene is blank or almost black');
  assert.deepEqual(errors, [], 'Browser errors');
  console.log('Quick smoke passed; full gameplay regression not run.');
} finally {
  await browser.close();
}
