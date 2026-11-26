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
            Object.assign(settings.pins[0], {mode:1, device:2, normal:{type:4,value:1}});
            const transport = {closed:false,close:async()=>{}}; window.testRaw=713;
            window.testUI = mount({document,navigator:{hid:{}},confirm:()=>true,fixture:{settings,active:structuredClone(settings),transport,client:{transport,inputs:async()=>[1|(1<<20),0,0,1<<20,0,0],live:async()=>({raw:window.testRaw,position:12}),nudge:async()=>({status:2,sensor:4,address:0x18,errors:0,samples:32,seen:true,raw:[-123,456],filtered:[-10,20]})},outputStatusRead:async()=>0}});
            // The fixture deliberately sets the analog pin's digital bits as well.
            document.dispatchEvent(new Event('visibilitychange'));
        }''')
        expect(page).to_have_title('LWCLONEU2_WEB | Configurator')
        expect(page.locator('#import')).to_have_text('Load Config')
        expect(page.locator('#export')).to_have_text('Save Config')
        expect(page.locator('.toolbar #import + #save')).to_have_text('Save & Verify')
        page.locator('[data-tab-button="inputs"]').click()
        analog = page.locator('[data-input-block="20"]')
        digital = page.locator('[data-input-block="0"]')
        expect(analog.locator('.input-current')).to_have_text('713')
        expect(analog.locator('.input-latched')).to_be_hidden()
        expect(page.locator('.input-adc')).to_have_count(0)
        expect(digital.locator('.input-current')).to_have_text('ON')
        def inline(id):
            assert page.locator(f'label:has(#{id})').evaluate('el => getComputedStyle(el).flexDirection === "row" && Math.abs(el.querySelector("input").getBoundingClientRect().top + el.querySelector("input").getBoundingClientRect().height/2 - (el.querySelector("span").getBoundingClientRect().top + el.querySelector("span").getBoundingClientRect().height/2)) < 2')
        inline('night-toggle')
        page.locator('#wizard-panel summary').click()
        expect(page.locator('#wizard-start')).to_be_enabled()
        page.locator('#wizard-start').click()
        for raw in [20, 512, 990]:
            page.evaluate(f'window.testRaw={raw}')
            page.locator('#wizard-capture').click()
        expect(page.locator('#wizard-apply')).to_be_enabled()
        page.locator('#wizard-apply').click()
        expect(page.locator('#minimum')).to_have_value('20')
        expect(page.locator('#center')).to_have_value('512')
        expect(page.locator('#maximum')).to_have_value('990')
        page.evaluate('window.testRaw=713')
        # Draft-only A1 cannot provide ADC samples until the assignment is saved.
        page.locator('#pin-table tr[data-index="21"] td:nth-child(2) select').select_option('2')
        page.locator('#cal-pin').select_option('21')
        expect(page.locator('#wizard-save')).to_be_visible()
        expect(page.locator('#wizard-start')).to_be_disabled()
        expect(page.locator('#capture-minimum')).to_be_disabled()
        expect(page.locator('#minimum')).to_be_enabled()
        expect(page.locator('#wizard-step')).to_contain_text('Save & Verify first')
        page.locator('#cal-pin').select_option('20')
        expect(page.locator('#wizard-save')).to_be_hidden()
        expect(page.locator('#wizard-start')).to_be_enabled()
        page.locator('#pin-table tr[data-index="21"] td:nth-child(2) select').select_option('0')
        page.locator('#pin-table tr[data-index="20"] td:nth-child(2) select').select_option('1')
        expect(analog.locator('.input-current')).to_have_text('Save to apply')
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
        page.locator('[data-tab-button="inputs"]').click()
        page.locator('#pin-search').fill('D2')
        expect(page.locator('#pin-table tr[data-index="0"]')).to_be_visible()
        expect(page.locator('#pin-table tr[data-index="1"]')).to_be_hidden()
        page.locator('#pin-search').fill('')
        page.locator('[data-tab-button="setup"]').click()
        expect(page.locator('[data-map-pin]')).to_have_count(68)
        expect(page.locator('[data-map-alias]')).to_have_count(2)
        expect(page.locator('.mega-art')).to_have_count(1)
        page.locator('[data-map-pin="20"]').click()
        expect(page.locator('[data-tab-button="inputs"]')).to_have_attribute('aria-selected','true')
        page.locator('[data-tab-button="setup"]').click()
        expect(page.locator('#wiring-body tr')).to_have_count(70)
        page.locator('#template').select_option('input')
        page.locator('#template-preview').click()
        expect(page.locator('#template-summary')).to_contain_text('Button 68')
        page.locator('#template-apply').click()
        assert page.evaluate('window.testUI.session.settings.pins[67].normal.value') == 68
        page.locator('#undo').click()
        assert page.evaluate('window.testUI.session.settings.pins[67].normal.value') == 0
        page.locator('#redo').click()
        assert page.evaluate('window.testUI.session.settings.pins[67].normal.value') == 68
        expect(page.locator('#theme')).to_have_count(0)
        expect(page.locator('html')).to_have_attribute('data-theme','dark')
        expect(page.locator('#rgb-editor')).to_have_count(0)
        assert not errors, errors
        # Run the actual simulator entry point, not a fixture. Any access to
        # real navigator.hid is a failure, even if hardware is attached.
        sim = browser.new_page(viewport={'width': 1280, 'height': 900})
        sim.on('pageerror', lambda e: errors.append(str(e)))
        sim.add_init_script("Object.defineProperty(navigator,'hid',{get(){throw new Error('Simulator accessed real WebHID')}})")
        sim.goto(f'http://127.0.0.1:{server.server_port}/?sim=1')
        expect(sim.locator('#sim-panel')).to_be_visible()
        expect(sim.locator('#board-select option')).to_have_count(3)
        expect(sim.locator('#connection')).to_have_text('Simulated · connected')
        expect(sim.locator('[data-tab-button="setup"]')).to_have_attribute('aria-selected','true')
        expect(sim.locator('[data-map-pin="20"]')).to_have_class('map-pin plunger')
        # Clean settings can be verified, and typing updates immediately without blur.
        expect(sim.locator('#save')).to_be_enabled()
        sim.locator('#save').click()
        expect(sim.locator('#dirty')).to_have_text('Configuration loaded')
        expect(sim.locator('#save')).to_be_enabled()
        sim.locator('[data-tab-button="inputs"]').click()
        sim.locator('#behaviour-pin').select_option('0')
        sim.locator('#behaviour-mode').select_option('2')
        sim.locator('#save').click()
        expect(sim.locator('#dirty')).to_have_text('Configuration loaded')
        sim.locator('#behaviour-time').fill('125')
        expect(sim.locator('#dirty')).to_have_text('Unsaved changes')
        expect(sim.locator('#save')).to_be_enabled()
        sim.locator('#behaviour-time').fill('9')
        expect(sim.locator('#save')).to_be_disabled()
        expect(sim.locator('#validation')).to_contain_text('timing')
        sim.locator('#behaviour-time').fill('125')
        expect(sim.locator('#save')).to_be_enabled()
        sim.locator('#save').click()
        expect(sim.locator('#dirty')).to_have_text('Configuration loaded')
        sim.locator('#load').click()
        expect(sim.locator('#behaviour-time')).to_have_value('125')
        sim.locator('[data-tab-button="setup"]').click()
        sim.locator('[data-map-pin="20"]').click()
        expect(sim.locator('#center-field')).to_be_hidden()
        expect(sim.locator('#deadzone-field')).to_be_hidden()
        expect(sim.locator('#reverse')).to_be_visible()
        sim.locator('#wizard-panel summary').click()
        expect(sim.locator('#wizard-start')).to_be_enabled()
        sim.locator('#wizard-start').click()
        for raw in [100,900]:
            sim.locator('#sim-adc').evaluate(f"el=>{{el.value={raw};el.dispatchEvent(new Event('input'))}}")
            sim.locator('#wizard-capture').click()
        expect(sim.locator('#wizard-apply')).to_be_enabled()
        sim.locator('#wizard-apply').click()
        expect(sim.locator('#minimum')).to_have_value('100')
        expect(sim.locator('#maximum')).to_have_value('900')
        sim.locator('#save').click()
        expect(sim.locator('#dirty')).to_have_text('Configuration loaded')
        sim.locator('#board-name').fill('Demo Renamed')
        sim.locator('#save').click()
        expect(sim.locator('#connection')).to_have_text('Waiting for controller')
        sim.locator('#sim-reboot').click()
        expect(sim.locator('#connection')).to_have_text('Simulated · connected')
        expect(sim.locator('#board-name')).to_have_value('Demo Renamed')
        sim.locator('#board-select').select_option('2')
        expect(sim.locator('#board-name')).to_have_value('Demo Arcade')
        assert not errors, errors
        browser.close()
    server.shutdown()
print('Web configurator browser regression passed.')
