(function () {
    'use strict';
    const {Model}=window.HornoMock;
    const byId=id=>document.getElementById(id);
    function example(kind,large=false) {
        const model=new Model();
        model.state.wifi=true; model.state.timeView=1;
        model.state.run.phase=kind==='heat' || kind==='cool'?'Preheat':'Running';
        model.state.run.wait=kind==='cool'?'down':'up';
        model.state.run.elapsed=kind==='heat' || kind==='cool'?0:4680;
        model.actual=kind==='heat'?33:kind==='cool'?70:kind==='program'?49.4:59.4;
        if(kind==='program' || kind==='cool') {
            model.state.slots[0]={temp:80,hours:2}; model.state.slots[1]={temp:50,hours:3};
            model.state.programs[0]=[0,1,0,1]; model.state.names[0]='FRUTAS'; model.state.selected=0;
            Object.assign(model.state.run,{kind:'program',temp:50,hours:3,index:1,source:0,steps:model.resolve(0)});
        }
        model.clock=()=> '14:32';
        model.observedActive=true;
        model.home('start');
        if(large) model.wall=30;
        if(kind==='done') { model.view();model.state.run.phase='Done';model.state.run.elapsed=model.state.run.hours*3600;model.beginCooldown(); }
        return model;
    }
    function paint(lcd,model) {
        const view=model.view();
        if(!lcd.children.length) for(let i=0;i<80;i++) {
            const cell=document.createElement('span'); cell.className='cell'; cell.setAttribute('aria-hidden','true'); lcd.append(cell);
        }
        [...view.rows.join('')].forEach((char,i)=>window.HornoLargeTemperature.paint(lcd.children[i],char));
        lcd.setAttribute('aria-label',view.finish?'FIN. Ciclo completo.':view.reading?`${model.actual.toFixed(1)} grados Celsius. ${view.rows.slice(2).join('. ')}`:view.rows.join('. '));
    }
    const gallery=byId('reading-gallery');
    for(const [kind,title,caption] of [
        ['manual','Manual · 59,4 °C','Objetivo 60 °C, 8 h; quedan 6:42 de mantenimiento.'],
        ['heat','Precalentamiento · 33,0 °C','La lectura grande también aparece antes de empezar a contar.'],
        ['program','P01 · paso B02/04','El programa y el paso quedan visibles junto al objetivo y la duración.'],
        ['cool','Enfriamiento · 70,0 °C','BAJA identifica la espera hasta 50 °C; el contador del paso aún no comenzó.'],
        ['done','Ciclo completo · FIN','Primer giro o pulsación lo cierra sin acciones. No vuelve a aparecer para ese ciclo.']
    ]) {
        const figure=document.createElement('figure');
        const device=document.createElement('div'); device.className='device';
        const heading=document.createElement('div'); heading.className='device-top'; heading.textContent=title;
        const bezel=document.createElement('div'); bezel.className='lcd-bezel';
        const lcd=document.createElement('div'); lcd.className='lcd'; lcd.setAttribute('role','img');
        bezel.append(lcd); device.append(heading,bezel);
        const description=document.createElement('figcaption'); description.textContent=caption;
        figure.append(device,description); gallery.append(figure);
        paint(lcd,example(kind,true));
    }
    let model=example('manual'),previous=performance.now();
    function render() {
        paint(byId('reading-lcd'),model);
        byId('reading-state').textContent=model.finish?'Ciclo completo · FIN, tocá el encoder para cerrar':model.state.run.phase==='Done'?'Finalizado · FIN ya cerrado':model.reading?'Lectura grande · tocá el encoder para volver':`Principal · lectura grande en ${Math.max(0,Math.ceil(30-model.wall+model.readingSince))} s sin actividad`;
    }
    byId('reading-case').addEventListener('change',event=>{model=example(event.target.value);render();});
    byId('reading-skip').addEventListener('click',()=>{model.readingSince=model.wall-30;render();});
    byId('reading-turn').addEventListener('click',()=>{model.rotate(1);render();});
    byId('reading-press').addEventListener('click',()=>{model.press();render();});
    setInterval(()=>{
        const now=performance.now(),dt=Math.min(1,(now-previous)/1000); previous=now;
        model.tick(dt);render();
    },100);
    render();
}());
