const {test}=require('node:test');
const assert=require('node:assert/strict');
const {Model}=require('../mockup/ui.js');
const S=require('../mockup/ssr-control.js');
function choose(m,label) {
    const i=m.items().findIndex(v=>v.label.startsWith(label));
    assert.notEqual(i,-1,`${m.page}: ${label}`); m.rotate(i-m.focus); m.press();
}

test('CFG PID-Autotune mantiene borradores, confirma autotune y el timeout no inicia ni cancela',()=>{
    const writes=[],m=new Model(null,s=>writes.push(s));
    choose(m,'config'); choose(m,'PID-Autotune');
    choose(m,'Histeresis'); choose(m,'PI');
    assert.equal(m.items()[0].label,'PI Sin Calibrar');
    m.controlDraft=2; assert.equal(m.items()[0].label,'PID Sin Calibrar');m.controlDraft=1;
    assert.equal(m.state.control.mode,0); assert.equal(writes.length,0);
    choose(m,'[Guardar control]'); assert.equal(m.error,true); assert.equal(writes.length,0);
    choose(m,'Objetivo tune:'); m.rotate(100); m.press();
    assert.equal(m.tuneTarget,75);
    choose(m,'Iniciar autotune'); choose(m,'[No]'); assert.equal(m.tuner.running(),false);
    choose(m,'Iniciar autotune'); m.tick(14); assert.equal(m.page,'confirm');
    m.tick(1); assert.equal(m.page,'main'); assert.equal(m.tuner.running(),false);
    choose(m,'config'); choose(m,'PID-Autotune'); choose(m,'Iniciar autotune'); choose(m,'[Si]');
    assert.equal(m.tuner.running(),true); assert.equal(m.state.run.phase,'Idle'); assert.equal(m.state.run.elapsed,0);
    m.tick(10); assert.equal(m.fan,true); assert.equal(m.relay,true);
    choose(m,'config'); choose(m,'PID-Autotune'); choose(m,'Ver parametros');
    m.tick(14); assert.equal(m.page,'controlInfo'); m.tick(1);
    assert.equal(m.page,'main'); assert.equal(m.tuner.running(),true);
    assert.match(m.view().rows[3],/SINTONIZANDO/);
    choose(m,'start'); choose(m,'[Si]');
    assert.equal(m.tuner.running(),false); assert.equal(m.relay,false); assert.equal(m.fan,false);
});

test('guardar calibracion exige resultado completo; persiste modo sin iniciar y reboot no retoma autotune',()=>{
    const m=new Model(); m.startAutotune(); m.tick(12);
    const reboot=new Model(m.state); assert.equal(reboot.tuner.running(),false);
    m.stop(); m.tuner.state='Ready'; m.tuner.result={mode:1,kuMilli:32000,periodMs:60000,temperature:60}; m.controlDraft=2;
    m.saveControl(); assert.equal(m.state.control.mode,2); assert.equal(m.state.run.phase,'Idle'); assert.equal(m.relay,false);
    const restored=new Model(m.state); assert.equal(restored.state.control.mode,2); assert.equal(restored.tuner.running(),false);
    choose(restored,'config'); choose(restored,'PID-Autotune');
    assert.equal(restored.items()[0].label,'PID Calibrado');
    restored.controlDraft=1; assert.equal(restored.items()[0].label,'PI Sin Guardar');
    restored.controlDraft=0; assert.equal(restored.items()[0].label,'HIST. Sin Guardar');
    restored.controlDraft=2;restored.tuner.state='Ready';restored.tuner.result={...restored.state.control};
    assert.equal(restored.items()[0].label,'PID Sin Guardar');
    const invalid=JSON.parse(JSON.stringify(m.state)); invalid.control.periodMs=0;
    const failed=new Model(invalid); assert.equal(failed.state.run.phase,'StorageFault'); assert.equal(failed.relay,false);
});

test('PI: ventana 2 s e inhibicion inicial; no integra la saturacion ni acepta datos viejos',()=>{
    const c={mode:1,kuMilli:32000,periodMs:60000,temperature:60},r=new S.Regulator();
    assert.equal(r.update(9999,55,60,c),false);
    assert.equal(r.update(10000,55,60,c),true);
    assert.equal(r.update(10999,55,60,c),true);
    assert.equal(r.update(11000,55,60,c),false);
    r.reset(0);
    for(let ms=10000;ms<=300000;ms+=1000) assert.equal(r.update(ms,20,80,c),true);
    assert.equal(r.update(301000,80,80,c),false); assert.equal(r.power,0);
    assert.equal(r.update(305001,55,60,c),false);
});

test('autotune sintetico obtiene parametros y PI/PID funcionan sin convertirlos en calibracion real',()=>{
    const t=new S.Tuner(); assert.equal(t.start(0,25,60),true);
    let temperature=25; const delay=Array(21).fill(0);
    for(let ms=1000;ms<=2700000 && t.running();ms+=1000) {
        const on=t.update(ms,Math.round(temperature*16)/16);
        delay.push(on?1:0); const power=delay.shift(); temperature+=(25+80*power-temperature)/240;
    }
    assert.equal(t.state,'Ready'); assert.equal(S.calibrated(t.result),true);
    assert.ok(t.result.kuMilli>15000 && t.result.kuMilli<18000);
    assert.ok(t.result.periodMs>85000 && t.result.periodMs<105000);
    for(const mode of [1,2]) {
        const g=S.gains({...t.result,mode}); assert.ok(g.kp>0 && g.ti>0);
        assert.equal(g.td>0,mode===2);
    }
});

test('autotune aborta por sensor, limite, falta de respuesta y no puede iniciar durante ciclo',()=>{
    for(const reason of ['sensor','limit','flat']) {
        const m=new Model(); m.startAutotune();
        if(reason==='sensor') m.setTemperature(NaN);
        if(reason==='limit') m.setTemperature(68);
        if(reason==='flat') m.tick(181);
        assert.equal(m.tuner.running(),false); assert.equal(m.relay,false);
        assert.equal(m.state.control.mode,0);
    }
    const m=new Model(); m.start(); m.startAutotune();
    assert.equal(m.tuner.running(),false); assert.equal(m.state.run.phase,'Preheat');
});

test('lectura de parametros mantiene 80 celdas y objetivo editable conserva cursor numerico',()=>{
    const m=new Model(); choose(m,'config'); choose(m,'PID-Autotune');
    choose(m,'Objetivo tune:'); assert.deepEqual(m.view().cursor,{row:1,col:16,blink:true}); m.press();
    choose(m,'Ver parametros'); assert.match(m.view().rows[1],/SIN CALIBRACION/);
    assert.equal(m.view().rows.join('').length,80);
});
