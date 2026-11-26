#!/usr/bin/env python3
"""Optional UI regression test. Requires Python Playwright and Chromium.
Uses only an injected test session; never connects to hardware.
"""
import functools, http.server, os, threading
from pathlib import Path
from playwright.sync_api import sync_playwright, expect
root = Path(__file__).resolve().parents[1] / 'configurator'
class QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args): pass
with http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(QuietHandler, directory=str(root))) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    with sync_playwright() as pw:
        options = {'headless': True, 'args': ['--no-sandbox']}
        if os.environ.get('CHROMIUM_PATH'): options['executable_path'] = os.environ['CHROMIUM_PATH']
        browser = pw.chromium.launch(**options)
        page = browser.new_page(viewport={'width': 1280, 'height': 900})
        errors = []
        page.on('pageerror', lambda e: errors.append(str(e)))
        page.goto(f'http://127.0.0.1:{server.server_port}/?rewrite-test')
        page.evaluate('''async () => {
            const {mount} = await import('./app.mjs');
            const {defaults} = await import('./codec.mjs');
            const settings = defaults();
            Object.assign(settings.pins[20], {mode:2, device:2, axis:0});
            const transport = {closed:false,close:async()=>{}};
            window.testUI = mount({document,navigator:{hid:{}},confirm:()=>true,fixture:{settings,transport,client:{transport,inputs:async()=>[1|(1<<20),0,0,1<<20,0,0],live:async()=>({raw:713,position:12}),nudge:async()=>({status:2,sensor:4,address:0x18,errors:0,samples:32,seen:true,raw:[-123,456],filtered:[-10,20]})},outputStatusRead:async()=>0}});
            // The fixture deliberately sets the analog pin's digital bits as well.
            document.dispatchEvent(new Event('visibilitychange'));
        }''')
        expect(page).to_have_title('LWCLONEU2_WEB | Configurator')
        expect(page.locator('#import')).to_have_text('Load Config')
        expect(page.locator('#export')).to_have_text('Save Config')
        expect(page.locator('.toolbar #import + #save')).to_have_text('Save & Verify')
        analog = page.locator('[data-input-block="20"]')
        digital = page.locator('[data-input-block="0"]')
        expect(analog.locator('.input-current')).to_have_text('713')
        expect(analog.locator('.input-latched')).to_be_hidden()
        expect(page.locator('.input-adc')).to_have_count(0)
        expect(digital.locator('.input-current')).to_have_text('ON')
        def inline(id):
            assert page.locator(f'label:has(#{id})').evaluate('el => getComputedStyle(el).flexDirection === "row" && Math.abs(el.querySelector("input").getBoundingClientRect().top + el.querySelector("input").getBoundingClientRect().height/2 - (el.querySelector("span").getBoundingClientRect().top + el.querySelector("span").getBoundingClientRect().height/2)) < 2')
        inline('night-toggle')
        page.locator('#pin-table tr[data-index="20"] td:nth-child(2) select').select_option('1')
        expect(analog.locator('.input-current')).to_have_text('ON')
        row = page.locator('#pin-table tr[data-index="20"]')
        expect(row.get_by_label('A0 Press debounce')).to_have_value('5')
        row.get_by_label('A0 Press debounce').fill('1')
        row.get_by_label('A0 Press debounce').press('Tab')
        expect(row.get_by_label('A0 Press debounce')).to_have_value('1')
        expect(row.get_by_label('A0 Release debounce')).to_have_value('5')
        page.locator('#pin-table tr[data-index="20"] td:nth-child(2) select').select_option('3')
        expect(analog.locator('.input-current')).to_have_text('713')
        page.locator('#smoothing').select_option('3')
        expect(page.locator('#smoothing')).to_have_value('3')
        page.locator('[data-tab-button="output"]').click()
        inline('led-arm-output')
        expect(page.locator('#led-arm-output')).to_be_disabled() # dirty settings remain protected
        page.set_viewport_size({'width':390,'height':844})
        inline('led-arm-output')
        page.locator('[data-tab-button="inputs"]').click()
        inline('night-toggle')
        expect(analog.locator('.input-current')).to_have_text('713')
        page.locator('[data-bit="5"]').uncheck()
        expect(page.locator('#gpio-summary')).to_have_text('68 available inputs · 0 available outputs')
        expect(page.locator('[data-tab-button="output"]')).to_be_hidden()
        expect(page.locator('#pin-table tr[data-index="67"]')).to_be_visible()
        page.locator('[data-bit="5"]').check()
        expect(page.locator('#gpio-summary')).to_have_text('36 available inputs · 32 available outputs')
        page.locator('#gpio-allocation summary').click()
        page.locator('[data-direction="31"]').select_option('1')
        expect(page.locator('#gpio-summary')).to_have_text('37 available inputs · 31 available outputs')
        expect(page.locator('#pin-table tr[data-index="67"]')).to_be_visible()
        page.locator('[data-tab-button="output"]').click()
        expect(page.locator('#output-policy-table tr').nth(31)).to_be_hidden()
        page.locator('[data-tab-button="nudge"]').click()
        expect(page.locator('#nudge-status')).to_contain_text('LIS3DH')
        expect(page.locator('#nudge-values')).to_contain_text('-123 / 456')
        page.locator('#nudge-gain').fill('150')
        assert page.evaluate('window.testUI.session.settings.nudge.gain') == 150
        page.locator('#nudge-swap').check()
        assert page.evaluate('window.testUI.session.settings.nudge.orientation') == 1
        assert not errors, errors
        browser.close()
    server.shutdown()
print('Web configurator browser regression passed.')
