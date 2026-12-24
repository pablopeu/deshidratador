/* Adaptador de navegador: LCD, controles y almacenamiento simulado local. */
(function () {
    'use strict';
    const {Model,letters,pname,duration,active,fault}=window.HornoMock;
    const $=id=>document.getElementById(id);
    const storageKey='horno.ui.programas.v1';
    let saved=null;
    try {
        const text=localStorage.getItem(storageKey);
        if(text) saved=JSON.parse(text);
    } catch { saved={schema:-1}; }
    const model=new Model(saved,state=>localStorage.setItem(storageKey,JSON.stringify(state)));
    for(let id=0;id<10;id++) {
        const option=document.createElement('option'); option.value=id; option.textContent=pname(id); $('name-program').append(option);
    }
    const namePreview=()=>$('name-preview').textContent=window.HornoMock.sanitizeProgramName($('program-name').value) || '(sin nombre)';
    $('program-name').addEventListener('input',namePreview);
    $('name-program').addEventListener('change',()=>{ $('program-name').value=model.state.names[Number($('name-program').value)]; namePreview(); });
    $('program-name').value=model.state.names[0]; namePreview();
    $('name-save').addEventListener('click',()=>{ model.setProgramName(Number($('name-program').value),$('program-name').value); render(); });
    let rotation=0, speed=1, lastMessage=-1;
    const lcd=$('lcd');
    const cells=Array.from({length:80},()=>{
        const el=document.createElement('span'); el.className='cell'; el.setAttribute('aria-hidden','true'); lcd.append(el); return el;
    });
    function encoder(delta) {
        rotation+=delta*18; $('press').style.setProperty('--rotation',`${rotation}deg`);
        model.rotate(delta); render();
    }
    function press() { model.press(); render(); }
    $('left').addEventListener('click',()=>encoder(-1));
    $('right').addEventListener('click',()=>encoder(1));
    $('press').addEventListener('click',press);
    document.querySelector('.device').addEventListener('wheel',event=>{
        event.preventDefault(); encoder(event.deltaY>0?1:-1);
    },{passive:false});
    document.addEventListener('keydown',event=>{
        if($('simulator-panel').hidden || event.target.closest('[role="tab"]')) return;
        if(event.altKey || event.ctrlKey || event.metaKey || ['INPUT','SELECT','TEXTAREA'].includes(event.target.tagName)) return;
        if(['ArrowLeft','ArrowDown','ArrowRight','ArrowUp'].includes(event.key)) {
            event.preventDefault(); encoder(['ArrowLeft','ArrowUp'].includes(event.key)?-1:1);
        } else if(event.key==='Enter' || (event.key===' ' && event.target===lcd)) {
            if(event.target.tagName==='BUTTON') return;
            event.preventDefault(); press();
        }
    });
    $('temperature').addEventListener('input',event=>{ model.setTemperature(Number(event.target.value)); render(); });
    $('target').addEventListener('click',()=>{
        model.setTemperature(model.settings().temp);
        if(fault(model.state.run.phase)) model.note('Lectura al objetivo. La falla sigue enclavada; requiere RESET local.',true);
        else model.note('Lectura simulada llevada al objetivo. El mantenimiento puede comenzar.');
        render();
    });
    $('hour').addEventListener('click',()=>{
        if(!active(model.state.run.phase)) model.note('Primero iniciá un ciclo desde el encoder.',true);
        else model.advanceHour(); render();
    });
    $('speed').addEventListener('change',event=>{ speed=Number(event.target.value); });
    $('pause-timeout').addEventListener('change',event=>{ model.pauseTimeout=event.target.checked; render(); });
    $('reboot').addEventListener('click',()=>{ if(model.persist()) location.reload(); });
    $('reading-preview').addEventListener('click',()=>{
        model.view();
        if(active(model.state.run.phase) && model.page==='main' && !model.editing) {
            model.readingSince=model.wall-30;
            model.note('Inactividad simulada: el primer giro o pulsación solo vuelve a la principal.');
        } else model.note('Iniciá un ciclo y volvé a la principal para probar la vista de lectura.');
        render();
    });
    $('example').addEventListener('click',()=>{
        if(window.confirm('¿Reemplazar la memoria de este mockup por el ejemplo A-B-A-C? Solo afecta este navegador.')) { model.loadExample(); render(); }
    });
    $('clear').addEventListener('click',()=>{
        if(window.confirm('¿Vaciar las recetas y el ciclo de este mockup? Solo afecta este navegador.')) { model.clear(); render(); }
    });
    let lastLibrary='', lastRun='';
    function renderLibrary() {
        const serial=JSON.stringify([model.state.slots,model.state.programs,model.state.names]);
        if(serial===lastLibrary) return;
        lastLibrary=serial;
        $('slots').replaceChildren(...model.state.slots.map((slot,id)=>{
            const el=document.createElement('div'); el.className=`slot${slot?'':' empty'}`;
            const title=document.createElement('b'); title.textContent=letters[id];
            const value=document.createElement('span'); value.textContent=slot?`${slot.temp}° · ${slot.hours}h`:'vacío';
            el.append(title,value); return el;
        }));
        const programs=model.state.programs.flatMap((p,id)=>{
            if(!p) return [];
            const row=document.createElement('div'); row.className='program-row';
            const label=document.createElement('b'); label.textContent=pname(id)+(model.state.names[id]?' '+model.state.names[id]:'');
            const value=document.createElement('span'); value.textContent=`${p.map(i=>letters[i]).join('-')} · ${p.reduce((n,i)=>n+model.state.slots[i].hours,0)} h`;
            row.append(label,value); return [row];
        });
        if(!programs.length) { const el=document.createElement('div'); el.className='empty-programs'; el.textContent='Todavía no hay programas guardados.'; programs.push(el); }
        $('programs').replaceChildren(...programs);
    }
    function renderRun() {
        const r=model.state.run;
        const passed=r.steps.slice(0,r.index).reduce((n,v)=>n+v.hours*3600,0)+r.elapsed;
        const total=r.steps.reduce((n,v)=>n+v.hours*3600,0);
        $('run-mode').textContent=model.isCombined()?pname(model.state.selected):'MANUAL';
        $('run-summary').textContent=active(r.phase)
            ? r.kind==='program' ? `Paso ${r.index+1} de ${r.steps.length} · ${r.phase==='Preheat'?'esperando temperatura':'mantenimiento'}. Acumulado ${duration(passed)} de ${duration(total)} de mantenimiento.` : `Ciclo manual · ${r.phase==='Preheat'?'precalentando':'en marcha'} · ${duration(r.elapsed)} transcurrido.`
            : fault(r.phase)?`Falla enclavada. Resistencia OFF; ventilador ${model.fan?'ON':'OFF'}.`:model.cooling?'Enfriando: resistencia OFF; ventilador hasta 35 °C durante 30 s o máximo 20 min.':r.phase==='Done'?'Finalizado. Un nuevo inicio vuelve al primer paso.':'Sin ciclo activo.';
        const serial=JSON.stringify([r.steps,r.index,r.phase]);
        if(serial===lastRun) return;
        lastRun=serial;
        $('run-steps').replaceChildren(...r.steps.map((step,index)=>{
            const el=document.createElement('div'); el.className=`run-step${index===r.index?' current':''}`;
            const number=document.createElement('span'); number.className='step-index'; number.textContent=String(index+1).padStart(2,'0');
            const content=document.createElement('span'); content.className='step-content'; content.textContent=`${letters[step.id]} · ${step.hours} h a ${step.temp} °C`;
            const status=document.createElement('span'); status.className='step-state'; status.textContent=index<r.index?'COMPLETO':index===r.index?(r.phase==='Done'?'COMPLETO':'ACTUAL'):'';
            el.append(number,content,status); return el;
        }));
    }
    function render() {
        const v=model.view();
        v.rows.join('').split('').forEach((char,index)=>{
            window.HornoLargeTemperature.paint(cells[index],char);
            cells[index].className='cell';
            if(v.inverse[index]) cells[index].classList.add('inverse');
            if(v.cursor && index===v.cursor.row*20+v.cursor.col) cells[index].classList.add(v.cursor.blink?'blink':'underline');
        });
        lcd.setAttribute('aria-label',v.finish?'FIN. Ciclo completo. Girar o pulsar vuelve a la principal.':v.reading?`Temperatura real ${model.actual.toFixed(1)} grados Celsius. ${v.rows.slice(2).join('. ')}`:v.rows.join('. '));
        $('context-title').textContent=v.title;
        $('context-help').textContent=v.description;
        $('page-number').textContent=v.finish?'FIN':v.reading?'LECTURA':model.page==='main'?'PRINCIPAL':'MENÚ';
        $('timeout-label').textContent=model.pauseTimeout?'Timeout pausado':v.timeout?`Vuelve en ${v.remaining.toFixed(1)} s`:'Sin timeout';
        $('timeout-bar').style.width=`${v.timeout?100*v.remaining/v.timeout:0}%`;
        $('draft-state').textContent=model.slotDraft || model.programDraft?'Sin guardar':'';
        if(lastMessage!==model.messageId) {
            $('feedback').textContent=model.feedback;
            $('feedback').className=`feedback${model.error?' error':''}`;
            lastMessage=model.messageId;
        }
        $('save-state').textContent=model.state.run.phase==='StorageFault'?'ERROR':'LOCAL';
        $('relay-state').textContent=model.relay?'ON':'OFF';
        $('fan-state').textContent=model.fan?'ON':'OFF';
        $('relay-light').classList.toggle('on',model.relay);
        $('temperature-value').textContent=`${model.actual.toFixed(1)} °C`;
        $('temperature').value=model.actual;
        renderLibrary(); renderRun();
    }
    let previous=performance.now();
    setInterval(()=>{
        const now=performance.now();
        const elapsed=Math.min(1,(now-previous)/1000); previous=now;
        model.tick(elapsed,speed); render();
    },100);
    // Los comandos del mockup pueden inspeccionarse en QA sin acceder a hardware.
    window.mockup={model,render,encoder,press};
    render();
}());
