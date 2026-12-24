const {test}=require('node:test');
const assert=require('node:assert/strict');
const {Model,validState}=require('../mockup/ui.js');

// Recorrer los mismos focos y pulsaciones que el encoder, sin navegar por atajos.
function choose(model,label) {
    const index=model.items().findIndex(item=>item.label.startsWith(label));
    assert.notEqual(index,-1,`No existe ${label} en ${model.page}`);
    model.rotate(index-model.focus);
    model.press();
}
function slot(model,letter,temp,hours) {
    choose(model,letter+' ');
    choose(model,'Temperatura:'); model.rotate(temp-model.slotDraft.temp); model.press();
    choose(model,'Horas:'); model.rotate(hours-model.slotDraft.hours); model.press();
    choose(model,'[Guardar]');
}
function selectedExample() {
    const model=new Model(); model.loadExample();
    choose(model,'mode'); choose(model,'[Biblioteca]'); choose(model,'Programas'); choose(model,'P01');
    choose(model,'Seleccionar'); choose(model,'Elegir');
    return model;
}

test('crear A/B/C y armar A-B-A-C con giros, pulsaciones y guardado explícito',()=>{
    const writes=[];
    const model=new Model(null,state=>writes.push(state));
    choose(model,'mode'); choose(model,'[Biblioteca]'); choose(model,'Subprogramas');
    slot(model,'A',80,2); slot(model,'B',50,3); slot(model,'C',60,4);
    assert.equal(writes.length,3);
    choose(model,'[Volver]'); choose(model,'Programas'); choose(model,'P01'); choose(model,'Crear');
    for(const letter of ['A','B','A','C']) { choose(model,'Agregar paso'); choose(model,letter+' '); }
    assert.equal(writes.length,3);
    assert.equal(model.state.programs[0],null);
    choose(model,'[Guardar]');
    assert.deepEqual(model.state.programs[0],[0,1,0,2]);
    assert.equal(writes.length,4);
    choose(model,'Seleccionar'); choose(model,'Elegir');
    assert.equal(model.page,'main'); assert.equal(model.state.run.phase,'Idle');
    choose(model,'start');
    assert.equal(model.state.run.phase,'Preheat');
    assert.equal(model.state.run.steps.reduce((n,v)=>n+v.hours,0),11);
    assert.ok(validState(model.state));
});

test('timeout de 20 s en PRG descarta campos confirmados y secuencias sin guardar',()=>{
    const model=new Model();
    choose(model,'mode'); choose(model,'[Biblioteca]'); choose(model,'Subprogramas'); choose(model,'A vacio');
    choose(model,'Temperatura:'); model.rotate(20); model.press();
    model.tick(19.99); assert.equal(model.page,'slotEdit');
    model.tick(.01); assert.equal(model.page,'main'); assert.equal(model.state.slots[0],null);
    model.loadExample(); choose(model,'mode'); choose(model,'[Biblioteca]'); choose(model,'Programas'); choose(model,'P01'); choose(model,'Editar');
    choose(model,'Agregar paso'); choose(model,'C ');
    model.tick(20);
    assert.deepEqual(model.state.programs[0],[0,1,0,2]);
    assert.equal(model.programDraft,null);
});

test('insertar, cambiar y quitar pasos; límites de 20 y programa vacío',()=>{
    const model=selectedExample();
    choose(model,'mode'); choose(model,'[Biblioteca]'); choose(model,'Programas'); choose(model,'P02'); choose(model,'Crear');
    choose(model,'[Guardar]'); assert.equal(model.error,true); assert.equal(model.state.programs[1],null);
    choose(model,'Agregar'); choose(model,'A ');
    choose(model,'01 A'); choose(model,'Insertar'); choose(model,'B ');
    assert.deepEqual(model.programDraft.steps,[1,0]);
    choose(model,'01 B'); choose(model,'Cambiar'); choose(model,'C ');
    assert.deepEqual(model.programDraft.steps,[2,0]);
    choose(model,'02 A'); choose(model,'Quitar');
    assert.deepEqual(model.programDraft.steps,[2]);
    for(let i=1;i<20;i++) { choose(model,'Agregar'); choose(model,'A '); }
    choose(model,'Agregar'); assert.equal(model.page,'programEdit');
    assert.equal(model.programDraft.steps.length,20); assert.match(model.feedback,/20 pasos/);
    choose(model,'[Guardar]'); assert.equal(model.state.programs[1].length,20);
});

test('bajada espera temperatura; la segunda A usa la copia congelada',()=>{
    const model=selectedExample(); choose(model,'start');
    model.setTemperature(80); assert.equal(model.state.run.phase,'Running');
    choose(model,'mode'); choose(model,'[Biblioteca]'); choose(model,'Subprogramas'); slot(model,'A',70,1);
    assert.deepEqual(model.state.slots[0],{temp:70,hours:1});
    assert.equal(model.state.run.steps[2].temp,80);
    model.advanceHour(); model.advanceHour();
    assert.equal(model.state.run.index,1); assert.equal(model.state.run.phase,'Preheat');
    assert.equal(model.state.run.elapsed,0); assert.equal(model.relay,false);
    model.advanceHour(); assert.equal(model.state.run.elapsed,0);
    model.setTemperature(50);
    for(let i=0;i<3;i++) model.advanceHour();
    assert.equal(model.state.run.index,2); assert.equal(model.state.run.temp,80); assert.equal(model.state.run.hours,2);
    model.setTemperature(80); model.advanceHour(); model.advanceHour();
    assert.equal(model.state.run.index,3); assert.equal(model.state.run.phase,'Preheat');
    model.setTemperature(60); for(let i=0;i<4;i++) model.advanceHour();
    assert.equal(model.state.run.phase,'Done'); assert.equal(model.relay,false);
    assert.ok(validState(model.state));
});

test('reinicio restaura paso y contador; no suma tiempo fuera del navegador',()=>{
    const model=selectedExample(); choose(model,'start'); model.setTemperature(80); model.tick(100);
    const saved=JSON.parse(JSON.stringify(model.state));
    const restored=new Model(saved);
    restored.tick(2); assert.equal(restored.state.run.elapsed,100);
    restored.tick(1); assert.equal(restored.state.run.elapsed,101);
    assert.equal(restored.state.run.phase,'Running'); assert.equal(restored.state.run.index,0);
});

test('borrado usado rechazado, parada requiere Sí y timeout no detiene',()=>{
    const model=selectedExample(); choose(model,'start');
    choose(model,'mode'); choose(model,'[Biblioteca]'); choose(model,'Subprogramas'); choose(model,'A '); choose(model,'Borrar'); choose(model,'[Si]');
    assert.match(model.feedback,/usado en P01/); assert.notEqual(model.state.slots[0],null);
    model.home('start'); choose(model,'start'); model.rotate(1); model.tick(5);
    assert.equal(model.state.run.phase,'Preheat'); assert.equal(model.page,'main');
    choose(model,'start'); choose(model,'[Si]');
    assert.equal(model.state.run.phase,'Idle');
    choose(model,'start'); assert.equal(model.state.run.index,0);
});

test('falla enclavada, RESET local y fallo de guardado mantienen OFF',()=>{
    const model=selectedExample(); choose(model,'start'); model.setTemperature(85);
    assert.equal(model.state.run.phase,'Overheat'); assert.equal(model.relay,false);
    model.setTemperature(83); choose(model,'start'); choose(model,'[Si]');
    assert.equal(model.state.run.phase,'Overheat');
    model.setTemperature(82); choose(model,'start'); choose(model,'[Si]');
    assert.equal(model.state.run.phase,'Idle'); assert.equal(model.relay,false);
    const failing=new Model(null,()=>{throw new Error('quota');});
    choose(failing,'temp'); failing.rotate(1); failing.press();
    assert.equal(failing.state.run.phase,'StorageFault'); assert.equal(failing.relay,false);
    const transition=selectedExample(); choose(transition,'start'); transition.setTemperature(80);
    transition.advanceHour(); transition.advanceHour(); transition.setTemperature(50);
    transition.save=state=>{if(state.run.index===2) throw new Error('quota at transition');};
    for(let i=0;i<3;i++) transition.advanceHour();
    assert.equal(transition.state.run.phase,'StorageFault'); assert.equal(transition.relay,false);
    transition.tick(20); assert.equal(transition.relay,false);
});

test('LCD de 80 celdas, CONFIG preservado, modo fin y timeout AP independiente',()=>{
    const model=selectedExample(); choose(model,'start'); model.setTemperature(80);
    assert.equal(model.view().rows[1].slice(12,19),'Dur 02h');
    assert.equal(model.view().rows[2].slice(8,18),'[CFG][P01]');
    assert.equal(model.view().rows[2].slice(18),' -');
    choose(model,'config');
    assert.deepEqual(model.view().rows.map(v=>v.length),[20,20,20,20]);
    assert.equal(model.view().rows[1].slice(-7),'v1.9.11');
    choose(model,'Tiempo'); choose(model,'Hora de finalizacion');
    model.tick(5); assert.match(model.view().rows[1],/Fin  --:--/);
    choose(model,'config'); choose(model,'WiFi'); choose(model,'[Config.]');
    model.tick(5); assert.equal(model.page,'main'); assert.equal(model.view().rows[2][19],'A');
    model.tick(295); assert.equal(model.view().rows[2][19],'-');
});

test('timeout conserva el foco de origen en CFG y sus pantallas anidadas',()=>{
    const writes=[];
    const model=new Model(null,state=>writes.push(state));
    for(const nested of [null,'WiFi','Reloj RTC','Ayuda']) {
        choose(model,'config');
        if(nested) choose(model,nested);
        model.tick(4.99); assert.notEqual(model.page,'main');
        model.tick(.01);
        assert.equal(model.page,'main');
        assert.equal(model.mainItems()[model.focus],'config');
        assert.equal(model.view().rows[2].slice(8,13),'>CFG]');
    }
    choose(model,'config'); choose(model,'Volver');
    assert.equal(model.mainItems()[model.focus],'config');
    choose(model,'mode'); choose(model,'[Biblioteca]'); model.tick(5); assert.equal(model.page,'mode'); model.tick(15.01);
    assert.equal(model.page,'main');
    assert.equal(model.mainItems()[model.focus],'mode');
    assert.equal(writes.length,0);
});

test('subprogramas primero y ayuda desplazable completa, acotada y sin escrituras',()=>{
    const writes=[];
    const model=new Model(null,state=>writes.push(state));
    choose(model,'mode'); choose(model,'[Biblioteca]');
    assert.deepEqual(model.items().map(item=>item.label),['Subprogramas','Programas','[Ayuda Programas]','[Volver]']);
    choose(model,'[Ayuda Programas]');
    assert.match(model.view().rows[0],/Los subprogramas/);
    const first=model.view().rows[0];
    model.tick(19); model.rotate(1); model.tick(19);
    assert.equal(model.page,'help'); assert.notEqual(model.view().rows[0],first);
    model.rotate(1000);
    assert.match(model.view().rows.join(' '),/manual/i);
    const end=model.context.offset; model.rotate(1); assert.equal(model.context.offset,end);
    model.rotate(-1000); assert.equal(model.context.offset,0);
    assert.equal(model.view().rows[0],first);
    assert.ok(model.view().rows.every(line=>line.length===20));
    model.press();
    assert.equal(model.page,'mode'); assert.equal(model.items()[model.focus].label,'[Ayuda Programas]');
    assert.equal(writes.length,0);
});

test('CFG ofrece ayuda y Volver a la derecha; volver a manual sigue disponible',()=>{
    const model=selectedExample();
    choose(model,'config');
    assert.deepEqual(model.view().rows,['>Reloj RTC          ',' WiFi        v1.9.11',' PID-Autotune  Ayuda',' Tiempo       Volver']);
    choose(model,'Ayuda');
    assert.match(model.view().rows[0],/Reloj RTC:/i);
    let text='';
    for(let i=0;i<60;i++) { text+=model.view().rows.join(' '); model.rotate(1); }
    for(const word of ['Reloj RTC','WiFi','Tiempo','Pas:','Res:','Fin:','5 minutos']) assert.ok(text.toLowerCase().includes(word.toLowerCase()),word);
    model.press();
    assert.equal(model.page,'config'); assert.equal(model.view().rows[2],' PID-Autotune >Ayuda');
    choose(model,'Volver');
    choose(model,'mode'); choose(model,'[Biblioteca]'); choose(model,'Programas'); choose(model,'Volver a manual');
    assert.equal(model.state.selected,null);
    assert.equal(model.settings().temp,60); assert.equal(model.settings().hours,8);
    assert.deepEqual(model.state.programs[0],[0,1,0,2]);
});

test('nombres de ocho letras: memoria anterior, ASCII, listas y entrada sin desbordar',()=>{
    const {sanitizeProgramName}=require('../mockup/ui.js');
    assert.equal(sanitizeProgramName('  Piñás secas 🍏'),'PINAS SE');
    const old=new Model();old.loadExample();delete old.state.names;
    const model=new Model(old.state);
    assert.deepEqual(model.state.programs[0],[0,1,0,2]);
    assert.equal(model.state.names[0],'');
    assert.ok(model.setProgramName(0,'ABCDEFGHIJK'));
    model.state.programs[0]=Array(20).fill(0);
    choose(model,'mode'); choose(model,'[Biblioteca]');choose(model,'Programas');
    assert.match(model.view().rows[0],/P01 ABCDEFGH 20 p\./);
    choose(model,'P01');
    assert.equal(model.view().rows[0].trimEnd(),'P01 ABCDEFGH 20 p.');
    assert.ok(model.view().rows.every(row=>row.length===20));
    const restored=new Model(model.state);
    assert.equal(restored.state.names[0],'ABCDEFGH');
    assert.equal(restored.state.run.phase,'Idle');
});

test('PRG separa programas guardados de Biblioteca; revisar y volver no selecciona ni escribe',()=>{
    const writes=[];
    const model=new Model(null,state=>writes.push(state));
    choose(model,'mode');
    assert.equal(model.page,'picker');
    assert.equal(model.view().rows[0].trim(),'SIN PROGRAMAS');
    assert.deepEqual(model.items().map(item=>item.label),['[Biblioteca]','[Volver]']);
    choose(model,'[Biblioteca]');
    assert.deepEqual(model.items().map(item=>item.label),['Subprogramas','Programas','[Ayuda Programas]','[Volver]']);
    choose(model,'[Volver]'); choose(model,'[Volver]');
    model.state.slots[0]={temp:60,hours:99};
    model.state.programs[2]=[0]; model.state.programs[9]=Array(20).fill(0);
    model.state.names[9]='ABCDEFGH';
    choose(model,'mode');
    assert.match(model.items()[0].label,/^P03 /);
    assert.match(model.items()[1].label,/^P10 ABCDEFGH 1980h$/);
    choose(model,'P10');
    assert.equal(model.page,'review');
    assert.equal(model.view().rows[0].trimEnd(),'P10 ABCDEFGH 20 p.');
    assert.equal(model.items()[1].label,'Total: 1980h');
    assert.equal(model.state.selected,null); assert.equal(writes.length,0);
    choose(model,'[Volver]'); choose(model,'P03');
    model.tick(20);
    assert.equal(model.page,'main'); assert.equal(model.state.selected,null);
    assert.equal(model.mainItems()[model.focus],'mode'); assert.equal(writes.length,0);
});

test('Elegir prepara Pxx sin arrancar; PRG inactivo, Pxx en marcha y acceso directo a ejecución',()=>{
    const model=new Model(); model.loadExample();
    choose(model,'mode'); choose(model,'P01'); choose(model,'Elegir');
    assert.equal(model.state.run.phase,'Idle');
    assert.equal(model.view().rows[2].slice(13,18),'[PRG]');
    assert.match(model.view().rows[3],/^P01 PARADO/);
    choose(model,'mode');
    assert.match(model.items()[model.focus].label,/^P01 /);
    choose(model,'[Volver]'); choose(model,'start');
    assert.equal(model.view().rows[2].slice(13,18),'[P01]');
    choose(model,'mode');
    assert.equal(model.view().rows[0].trim(),'CICLO EN MARCHA');
    assert.deepEqual(model.items().map(item=>item.label),['Ejecucion','[Biblioteca]','[Volver]']);
    choose(model,'Ejecucion');
    assert.equal(model.page,'execution');
    choose(model,'[Volver]'); choose(model,'[Volver]');
    choose(model,'start'); choose(model,'[Si]');
    assert.equal(model.view().rows[2].slice(13,18),'[PRG]');
    choose(model,'mode'); choose(model,'Volver a manual');
    assert.equal(model.state.selected,null); assert.equal(model.state.run.phase,'Idle');
    assert.deepEqual(model.state.programs[0],[0,1,0,2]);
});

test('principal de dos columnas conserva valores editables, pasos largos y fallas completas',()=>{
    const model=new Model();
    assert.equal(model.view().rows[0],'Real 25.0C  Obj>60C ');
    assert.equal(model.view().rows[1],'Pas  00:00  Dur 08h ');
    choose(model,'hours');
    model.rotate(91);
    assert.equal(model.view().rows[1].slice(12,19),'Dur>99h');
    assert.deepEqual(model.view().cursor,{row:1,col:16,blink:true});
    model.press();
    assert.equal(model.state.manual.hours,99);
    model.loadExample();
    model.state.programs[0]=Array(20).fill(0);
    model.home(); choose(model,'mode'); choose(model,'P01'); choose(model,'Elegir'); choose(model,'start');
    model.state.run.index=19; model.actual=-55;
    assert.equal(model.view().rows[0],'Real -55C A20/20 80C');
    model.setTemperature(85);
    assert.match(model.view().rows[3],/^EXCESO TEMP/);
    assert.equal(model.view().rows[2].slice(13,18),'[PRG]');
    assert.ok(model.view().rows.every(row=>row.length===20));
});
