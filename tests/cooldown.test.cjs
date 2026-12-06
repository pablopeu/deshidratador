const {test}=require('node:test');
const assert=require('node:assert/strict');
const {Model}=require('../mockup/ui.js');

function finishing() {
    const m=new Model();
    m.start(); m.setTemperature(60);
    m.state.run.elapsed=m.state.run.hours*3600-1;
    m.tick(1);
    assert.equal(m.state.run.phase,'Done');
    return m;
}

test('SSR y ventilador independientes; fin conserva contador y enfria hasta 35 C durante 30 s',()=>{
    const m=finishing(), elapsed=m.state.run.elapsed;
    assert.equal(m.relay,false); assert.equal(m.fan,true); assert.equal(m.cooling,true);
    assert.equal(m.view().finish,true);
    m.press();
    assert.match(m.view().rows[3],/ENFRIANDO/);
    m.setTemperature(35);
    for(let i=0;i<29;i++) m.tick(1);
    assert.equal(m.cooling,true);
    m.tick(1);
    assert.equal(m.cooling,false); assert.equal(m.fan,false); assert.equal(m.relay,false);
    assert.equal(m.state.run.elapsed,elapsed); assert.equal(m.state.run.phase,'Done');
});

test('excursion e invalida reinician estabilidad; sensor fallado conserva ventilacion acotada',()=>{
    const m=finishing();
    m.setTemperature(34);
    for(let i=0;i<20;i++) m.tick(1);
    m.setTemperature(36); m.tick(1); m.setTemperature(34);
    for(let i=0;i<29;i++) m.tick(1);
    assert.equal(m.cooling,true);
    m.setTemperature(NaN);
    assert.equal(m.state.run.phase,'SensorFault');
    assert.equal(m.cooling,true); assert.equal(m.fan,true); assert.equal(m.relay,false);
    m.tick(1200);
    assert.equal(m.cooling,false); assert.equal(m.fan,false); assert.equal(m.relay,false);
    assert.match(m.feedback,/no confirma temperatura/);
});

test('PARAR y falla de memoria/sobretemperatura apagan ambas salidas; nuevo inicio explicito sigue permitido',()=>{
    for(const action of ['stop','hot','storage','start','example','clear','sensorHot']) {
        const m=finishing();
        if(action==='stop') m.stop();
        if(action==='hot') m.setTemperature(85);
        if(action==='storage') { m.save=()=>{throw Error('write failed');}; m.persist(); }
        if(action==='start') m.start();
        if(action==='example') m.loadExample();
        if(action==='clear') m.clear();
        if(action==='sensorHot') { m.setTemperature(NaN); m.setTemperature(85); assert.equal(m.state.run.phase,'Overheat'); }
        assert.equal(m.cooling,false);
        if(action==='start') { assert.equal(m.state.run.phase,'Running'); assert.equal(m.fan,true); assert.equal(m.state.run.elapsed,0); }
        else { assert.equal(m.fan,false); assert.equal(m.relay,false); }
    }
});

test('Done restaurado repite enfriamiento acotado sin reiniciar el ciclo',()=>{
    const before=finishing(), m=new Model(before.state);
    assert.equal(m.cooling,true); assert.equal(m.relay,false);
    m.setTemperature(60); m.tick(1200);
    assert.equal(m.cooling,false); assert.equal(m.fan,false);
    assert.equal(m.state.run.phase,'Done'); assert.equal(m.state.run.elapsed,before.state.run.elapsed);
});
