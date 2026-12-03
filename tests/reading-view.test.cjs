const {test}=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const {Model}=require('../mockup/ui.js');
const font=require('../mockup/large-temperature.js');

function manual() {
    const model=new Model();
    model.start(); model.setTemperature(60); model.state.run.elapsed=4680;
    return model;
}
test('30 s de inactividad: primer giro o pulsación solo vuelve, sin editar ni escribir',()=>{
    for(const input of ['press','rotate']) {
        const model=manual();
        model.tick(29.999); assert.equal(model.view().reading,false);
        model.tick(.001); assert.equal(model.view().reading,true);
        const before=JSON.stringify(model.state), focus=model.focus;
        if(input==='press') model.press(); else model.rotate(4);
        assert.equal(model.view().reading,false);
        assert.equal(model.editing,null); assert.equal(model.focus,focus);
        assert.equal(JSON.stringify(model.state),before);
        model.tick(29.999); assert.equal(model.view().reading,false);
        model.tick(.002); assert.equal(model.view().reading,true);
    }
});

test('principal recuperada conserva PARAR; otro toque sí abre su confirmación',()=>{
    const model=manual(); model.home('start');
    model.tick(30); assert.equal(model.view().reading,true);
    model.press();
    assert.equal(model.page,'main'); assert.equal(model.state.run.phase,'Running');
    model.press(); assert.equal(model.page,'confirm');
    assert.equal(model.items()[model.focus].label,'[No]');
});

test('fin y fallas recuperan principal; menú y borrador no son tapados por los dígitos',()=>{
    for(const phase of ['Idle','Done','SensorFault','Overheat','StorageFault','SystemFault']) {
        const model=manual(); model.tick(30); assert.equal(model.view().reading,true);
        model.state.run.phase=phase; assert.equal(model.view().reading,false);
    }
    const model=manual(); model.mainPress('config'); model.pauseTimeout=true;
    model.tick(35); assert.equal(model.view().reading,false); assert.equal(model.page,'config');
    model.home('temp'); model.press(); model.tick(10);
    assert.equal(model.view().reading,false); assert.ok(model.editing);
});

test('vista grande conserva Pas/Res/Fin, WiFi y datos del paso de programa',()=>{
    const model=manual(); model.state.wifi=true; model.clock=()=> '14:32';
    model.tick(30); model.state.timeView=1;
    const view=model.view();
    assert.match(view.rows[2],/^MAN Obj60C 08h/);
    assert.equal(view.rows[2][19],'▥');
    assert.match(view.rows[3],/^Res 06:42 MANT 14:32/);
    assert.ok(view.rows.every(row=>row.length===20));
    model.state.timeView=2; model.state.rtcValid=false;
    assert.match(model.view().rows[3],/^Fin --:--/);
    model.loadExample(); model.state.selected=0; model.start(); model.setTemperature(80);
    model.advanceHour(); model.advanceHour(); model.tick(30);
    assert.equal(model.view().reading,true);
    assert.match(model.view().rows[2],/^P01 B02\/04 50C 03h/);
    assert.match(model.view().rows[3],/BAJA/);
});

test('mockup y firmware comparten cinco patrones, diez dígitos y c minúscula sin símbolo de grados',()=>{
    const header=fs.readFileSync(require.resolve('../Horno/LargeTemperature.h'),'utf8');
    const arrays=name=>[...header.match(new RegExp(name+'[^=]*= \\{([\\s\\S]*?)\\n\\};'))[1].matchAll(/\{([^}]+)\}/g)].map(match=>match[1].split(',').map(char=>char.trim()==="' '"?32:Number(char.trim())));
    assert.deepEqual(arrays('GLYPHS'),font.glyphs);
    assert.deepEqual(arrays('DIGITS'),font.digits);
    assert.deepEqual(header.match(/CELSIUS\[6\] = \{([^}]+)\}/)[1].split(',').map(Number),font.celsius);
    assert.deepEqual(font.celsius,[4,4,4,2,4,4]);
    for(const value of [-55,-5.2,0,12.3,59.4,80,125]) {
        const rows=Array.from({length:4},()=>Array(20).fill(' '));
        assert.equal(font.draw(value,rows),true);
        assert.equal(rows.flat().filter(c=>c.charCodeAt(0)===6).length,1);
        const right=rows[0].join('').trimEnd().length-1;
        assert.deepEqual(rows[0].slice(right-2,right+1).map(c=>c.charCodeAt(0)),font.celsius.slice(0,3));
        assert.deepEqual(rows[1].slice(right-2,right+1).map(c=>c.charCodeAt(0)),font.celsius.slice(3));
        assert.ok(rows.slice(0,2).flat().every(c=>c===' ' || (c.charCodeAt(0)>=2 && c.charCodeAt(0)<=6)));
        assert.ok(rows.flat().every(c=>c.charCodeAt(0)!==0 && c.charCodeAt(0)!==1));
    }
});
