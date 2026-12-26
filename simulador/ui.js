/* Modelo de interfaz del mockup. No contiene comunicacion con el ESP32. */
(function (root, factory) {
    if (typeof module === 'object' && module.exports) module.exports = factory(require('./large-temperature.js'),require('./ssr-control.js'));
    else root.HornoMock = factory(root.HornoLargeTemperature,root.HornoSsr);
}(typeof globalThis !== 'undefined' ? globalThis : this, function (largeTemperature,ssr) {
    'use strict';
    const letters = 'ABCDEFGHIJ';
    const pad = n => String(n).padStart(2, '0');
    const pname = n => `P${pad(n + 1)}`;
    const sanitizeProgramName = text => String(text).normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/[^A-Za-z0-9 \t\r\n_-]/g,'').toUpperCase().replace(/[ \t\r\n]+/g,' ').trim().slice(0,8).trimEnd();
    const clone = value => JSON.parse(JSON.stringify(value));
    const clamp = (value, low, high) => Math.max(low, Math.min(high, value));
    const duration = (seconds, ceil = false) => {
        const minutes = Math.max(0, ceil ? Math.ceil(seconds / 60) : Math.floor(seconds / 60));
        return `${pad(Math.floor(minutes / 60))}:${pad(minutes % 60)}`;
    };
    const active = phase => phase === 'Preheat' || phase === 'Running';
    const fault = phase => ['SensorFault', 'Overheat', 'StorageFault', 'SystemFault'].includes(phase);
    const phases = { Idle:'PARADO', Preheat:'CALENTANDO', Running:'EN MARCHA', Done:'FINALIZADO', SensorFault:'ERROR SENSOR', Overheat:'EXCESO TEMP', StorageFault:'ERROR MEMORIA', SystemFault:'ERROR SISTEMA' };
    // Filas de HelpText.h 1.9.0; respetar los saltos elegidos en el editor.
    const helpArticles = {
        "programs": [
            "Los subprogramas ",
            "forman parte de un ",
            "programa, no se ",
            "pueden usar sueltos.",
            "Permiten crear ",
            "ciclos de ",
            "temperatura/tiempo",
            "PRG, BIBLIOTECA para",
            "crear o editar.",
            "1. SUBPROGRAMAS:",
            "elija una letra A-J.",
            "Edite Temperatura(C)",
            "y duracion en horas;",
            "luego GUARDAR.",
            "Un programa combina",
            "subprogramas en un",
            "ciclo continuo.",
            "2. PROGRAMAS: elija",
            "P01-P10 y CREAR.",
            "AGREGAR PASO: elija",
            "letras, ej. A-B-A-C.",
            "GUARDAR. ",
            "PRG lista guardados.",
            "PRG: elija programa.",
            "Revise y pulse",
            "ELEGIR Pxx.",
            "INICIO comienza.",
            "BIBLIOTECA no inicia",
            "Cada paso espera su",
            "temperatura (C) para",
            " comenzar.",
            "Si no se guarda, ",
            "VOLVER o 20s timeout",
            "cancela los cambios.",
            "Al finalizar:",
            "ENFRIANDO. SSR OFF;",
            "ventilador hasta",
            "35C por 30s o 20min.",
            "PARAR cancela todo.",
            "Para usar manual:",
            "PRG, VOLVER A",
            "MANUAL."
        ],
        "config": [
            "RELOJ RTC: edita",
            "fecha y hora.",
            "GUARDAR aplica;",
            "VOLVER descarta.",
            "WIFI: muestra",
            "estado. ",
            "CONFIG. abre el ",
            "portal local por",
            "5 minutos.",
            "TIEMPO: elige PAS,",
            "RES o FIN en la",
            "pantalla principal.",
            "PAS: transcurrido.",
            "RES: restante. ",
            "FIN:hora de",
            "finalizacion.",
            "FIN: requiere RTC",
            "valido. ",
            "Al usar programas",
            "se estima contando",
            "el ultimo paso.",
            "En menu CFG, girar",
            "recorre opciones y",
            "pulsar entra. ",
            "Timeout 5seg vuelve",
            "a principal.",
            "SSR: resistencia.",
            "Ventilador separado.",
            "Al finalizar enfria",
            "hasta 35C por 30s;",
            "maximo 20 minutos.",
            "OTA espera ese fin.",
            "CFG > PID-Autotune.",
            "Sin calibrar usa",
            "HISTERESIS +/-2C.",
            "PI/PID: ventana 2s.",
            "AUTOTUNE: 30 a 75C,",
            "maximo 45 minutos.",
            "Solo estando parado",
            "y sensor estable.",
            "No cuenta las horas",
            "de mantenimiento.",
            "Confirme INICIAR.",
            "Revise el resultado",
            "y GUARDE CONTROL.",
            "Guardar no inicia.",
            "PARAR cancela todo.",
            "Si falla el sensor,",
            "aborta sin guardar.",
            "PID: 15s sin uso.",
            "Timeout del menu no",
            "cancela el ensayo."
        ]
    };
    const helpTerms = ['PID-Autotune','Subprogramas','Programas','Reloj RTC','WiFi','Tiempo','Pas','Res','Fin','Config.','Guardar','Volver a manual','Volver','Agregar paso','Seleccionar','Elegir','PRG','Biblioteca','INICIO','Crear'];
    // El firmware usa mayusculas; el mockup agrega el resaltado sin ocupar columnas.
    const helpLines = Object.fromEntries(Object.entries(helpArticles).map(([topic, lines]) => [topic, lines.map(text => {
        const inverse = Array(text.length).fill(false), normalized = text.toLowerCase();
        for (const term of helpTerms) {
            const query = term.toLowerCase();
            for (let start = normalized.indexOf(query); start >= 0; start = normalized.indexOf(query, start + query.length)) {
                if (!/[a-z]/i.test(text[start-1] || '') && !/[a-z]/i.test(text[start+query.length] || '')) inverse.fill(true,start,start+query.length);
            }
        }
        return {text,inverse};
    })]));
    function defaults() {
        return { schema:1, slots:Array(10).fill(null), programs:Array(10).fill(null), names:Array(10).fill(''), manual:{ temp:60, hours:8 }, control:ssr.empty(), selected:null, timeView:0, clockOffset:0, rtcManual:false, rtcValid:true, wifi:false, run:{ phase:'Idle', kind:'manual', temp:60, hours:8, elapsed:0, steps:[], index:0, source:null, wait:null } };
    }
    function validState(s) {
        const settings = v => v && Number.isInteger(v.temp) && v.temp >= 20 && v.temp <= 80 && Number.isInteger(v.hours) && v.hours >= 1 && v.hours <= 99;
        return s && s.schema === 1 && Array.isArray(s.slots) && s.slots.length === 10 && s.slots.every(v => v === null || settings(v)) &&
            Array.isArray(s.programs) && s.programs.length === 10 && s.programs.every(p => p === null || (Array.isArray(p) && p.length >= 1 && p.length <= 20 && p.every(id => Number.isInteger(id) && id >= 0 && id < 10 && s.slots[id]))) &&
            (s.names === undefined || (Array.isArray(s.names) && s.names.length === 10 && s.names.every(name => typeof name === 'string' && name === sanitizeProgramName(name)))) &&
            (s.control===undefined || ssr.valid(s.control)) && settings(s.manual) && (s.selected === null || (Number.isInteger(s.selected) && s.selected >= 0 && s.selected < 10 && s.programs[s.selected])) &&
            [0,1,2].includes(s.timeView) && Number.isFinite(s.clockOffset) && typeof s.rtcValid === 'boolean' && s.run && settings(s.run) &&
            Object.hasOwn(phases, s.run.phase) && ['manual','program'].includes(s.run.kind) && Number.isFinite(s.run.elapsed) && s.run.elapsed >= 0 && s.run.elapsed <= s.run.hours * 3600 &&
            Array.isArray(s.run.steps) && (s.run.kind === 'manual' || (s.run.steps.length >= 1 && s.run.steps.length <= 20 && Number.isInteger(s.run.index) && s.run.index >= 0 && s.run.index < s.run.steps.length && s.run.steps.every(v => settings(v) && Number.isInteger(v.id) && v.id >= 0 && v.id < 10)));
    }
    class Model {
        constructor(saved, save = () => {}) {
            this.state = saved && validState(saved) ? clone(saved) : defaults();
            if(!this.state.names) this.state.names=Array(10).fill('');
            if(!this.state.control) this.state.control=ssr.empty();
            this.regulator=new ssr.Regulator(); this.tuner=new ssr.Tuner();
            this.controlDraft=0; this.tuneTarget=60;
            this.save = save;
            this.page = 'main'; this.focus = 0; this.context = {}; this.stack = [];
            this.wall = 0; this.interacted = 0; this.sim = 0; this.lastOff = 0;
            this.reading=false; this.readingSince=0; this.observedActive=false;
            this.finish=false; this.finishPending=false; this.finishPreviousPhase='Idle';
            this.actual = 25; this.relay = false; this.demand = false;
            this.fan = false; this.cooling = false; this.cooldownSince = 0;
            this.cooldownLowSince = null; this.lastVentilation = 0;
            if(this.state.run.phase==='Done') this.beginCooldown();
            this.editing = null; this.slotDraft = null; this.programDraft = null;
            this.pauseTimeout = false; this.apUntil = 0; this.messageId = 0;
            this.helpOverrides = {};
            this.feedback = 'Listo para probar. PRG permite elegir un programa; Biblioteca permite crear o editar.';
            this.error = false;
            this.recovering = active(this.state.run.phase);
            if (saved && !validState(saved)) {
                this.state.run.phase = 'StorageFault';
                this.note('La memoria simulada no es válida. Usá Empezar de cero para reiniciar este mockup.', true);
            } else if (this.recovering) this.note('Ciclo simulado recuperado sin sumar el tiempo de cierre del navegador.');
        }
        note(message, error = false) { this.feedback = message; this.error = error; this.messageId++; }
        persist() {
            try { this.save(clone(this.state)); return true; }
            catch {
                this.state.run.phase = 'StorageFault'; this.output(false);
                this.cooling=false; this.fan=false; this.tuner.abort();
                this.note('No se pudo guardar en este navegador. La salida simulada queda OFF.', true);
                return false;
            }
        }
        output(on) { if (this.relay && !on) this.lastOff = this.sim; this.relay = on; }
        programLabel(id,width=19) {
            const name=this.state.names[id], count=this.state.programs[id]?.length || 0;
            const base=pname(id)+(name?' '+name:'');
            const text=base+(count?' '+pad(count)+' pasos':' vacio');
            return text.length>width?base+' '+pad(count)+' p.':text;
        }
        setProgramName(id,text) {
            if(!Number.isInteger(id) || id<0 || id>=10) return false;
            this.state.names[id]=sanitizeProgramName(text);
            if(this.persist()) { this.note(`${pname(id)}: nombre simulado ${this.state.names[id] || '(sin nombre)'}. No inicia el ciclo.`); return true; }
            return false;
        }
        selectedSteps() { return this.state.selected === null ? [] : this.resolve(this.state.selected); }
        pickerPrograms() { return active(this.state.run.phase) || fault(this.state.run.phase) ? [] : this.state.programs.flatMap((p,id)=>p?[id]:[]); }
        openPicker() {
            const selected=this.pickerPrograms().indexOf(this.state.selected);
            this.open('picker',{},Math.max(0,selected));
        }
        resolve(id) { return (this.state.programs[id] || []).map(slot => ({ id:slot, ...clone(this.state.slots[slot]) })); }
        isCombined() { return this.state.selected !== null; }
        settings() {
            const r = this.state.run;
            if (active(r.phase) || fault(r.phase) || r.phase === 'Done') return r;
            return this.isCombined() ? { ...this.selectedSteps()[0], phase:'Idle' } : { ...this.state.manual, phase:'Idle' };
        }
        mainItems() { return this.isCombined() || this.tuner.running() ? ['start','config','mode'] : ['temp','hours','start','config','mode']; }
        open(page, context = {}, focus = 0) {
            this.stack.push({ page:this.page, context:this.context, focus:this.focus });
            this.page = page; this.context = context; this.focus = focus; this.editing = null;
        }
        back() {
            const parent = this.stack.pop();
            if (!parent) return this.home();
            Object.assign(this, parent); this.editing = null;
            this.focus = Math.min(this.focus, Math.max(0, this.items().length - 1));
        }
        returnTo(page) { while (this.page !== page && this.stack.length) this.back(); }
        home(focus = 'mode') {
            this.page = 'main'; this.stack = []; this.context = {}; this.editing = null;
            this.slotDraft = null; this.programDraft = null;
            this.focus = Math.max(0, this.mainItems().indexOf(focus));
        }
        item(label, action) { return { label, action }; }
        defaultHelp(topic) {
            if(!Object.hasOwn(helpLines,topic)) throw new Error('Ayuda desconocida.');
            return clone(helpLines[topic]);
        }
        helpContent(topic) { return this.helpOverrides[topic] || helpLines[topic]; }
        setHelpContent(topic,lines) {
            if(!Object.hasOwn(helpLines,topic) || !Array.isArray(lines) || !lines.length ||
                !lines.every(line=>typeof line.text==='string' && line.text.length<=20 && Array.isArray(line.inverse) && line.inverse.length===line.text.length && line.inverse.every(v=>typeof v==='boolean'))) throw new Error('Texto de ayuda inválido.');
            this.helpOverrides[topic]=lines.map(line=>({text:line.text,inverse:[...line.inverse]}));
            while(this.helpOverrides[topic].length<4) this.helpOverrides[topic].push({text:'',inverse:[]});
            if(this.page==='help' && this.context.topic===topic) this.context.offset=clamp(this.context.offset,0,this.helpOverrides[topic].length-4);
        }
        items() {
            const item = (label, action) => this.item(label, action);
            const back = () => this.back();
            const s = this.state;
            switch (this.page) {
                case 'main': return this.mainItems().map(key => item(key, () => this.mainPress(key)));
                case 'picker': return [
                    ...this.pickerPrograms().map(id=>item(`${pname(id)} ${this.state.names[id].padEnd(8)} ${String(this.resolve(id).reduce((n,v)=>n+v.hours,0)).padStart(4)}h`,()=>this.open('review',{id,fingerprint:JSON.stringify(this.resolve(id))}))),
                    ...(this.isCombined() && !fault(s.run.phase) ? [active(s.run.phase) ? item('Ejecucion',()=>this.open('execution')) : item('Volver a manual',()=>this.selectManual())] : []),
                    item('[Biblioteca]',()=>this.open('mode')), item('[Volver]',back)
                ];
                case 'mode': return [item('Subprogramas', () => this.open('slots')), item('Programas', () => this.open('programs')), item('[Ayuda Programas]', () => this.open('help',{ topic:'programs',offset:0 })), item('[Volver]', back)];
                case 'slots': return [...s.slots.map((slot, id) => item(slot ? `${letters[id]} ${slot.temp}C ${pad(slot.hours)}h` : `${letters[id]} vacio`, () => {
                    this.slotDraft = { id, ...(slot ? clone(slot) : clone(s.manual)), original:slot ? clone(slot) : null };
                    this.open('slotEdit');
                })), item('[Volver]', back)];
                case 'slotEdit': {
                    const d = this.slotDraft;
                    return [item(`Temperatura: ${d.temp}C`, () => this.edit('slotTemp',d.temp,20,80)), item(`Horas:       ${pad(d.hours)}h`, () => this.edit('slotHours',d.hours,1,99)), item('[Guardar]', () => this.saveSlot()), item('[Volver]', () => { this.slotDraft = null; this.back(); }), ...(d.original ? [item('Borrar', () => this.confirm('Borrar subprograma?', 'La letra queda vacia', () => this.deleteSlot(d.id)))] : [])];
                }
                case 'programs': return [
                    ...(active(s.run.phase) && s.run.kind === 'program' ? [item('Ejecucion', () => this.open('execution'))] : []),
                    ...s.programs.map((p, id) => item(this.programLabel(id), () => this.open('programDetail',{ id }))),
                    ...(this.isCombined() && !active(s.run.phase) && !fault(s.run.phase) ? [item('Volver a manual', () => this.selectManual())] : []),
                    item('[Volver]', back)
                ];
                case 'programDetail': {
                    const id = this.context.id, p = s.programs[id];
                    return p ? [item('Seleccionar', () => this.open('review',{ id, fingerprint:JSON.stringify(this.resolve(id)) })), item('Editar pasos', () => this.editProgram(id)), item('[Volver]', back), item('Borrar', () => this.confirm('Borrar programa?', pname(id), () => this.deleteProgram(id)))] : [item('Crear', () => this.editProgram(id)), item('[Volver]', back)];
                }
                case 'programEdit': {
                    const d = this.programDraft;
                    return [...d.steps.map((id, index) => item(`${pad(index+1)} ${letters[id]} ${s.slots[id].temp}C ${pad(s.slots[id].hours)}h`, () => this.open('stepActions',{ index }))), item('Agregar paso', () => this.pickLetter('append')), item('[Guardar]', () => this.saveProgram()), item('[Volver]', () => { this.programDraft = null; this.back(); })];
                }
                case 'stepActions': return [item('Cambiar letra', () => this.pickLetter('change',this.context.index)), item('Insertar antes', () => this.pickLetter('insert',this.context.index)), item('Quitar paso', () => {
                    this.programDraft.steps.splice(this.context.index,1); this.programDraft.dirty = true;
                    this.returnTo('programEdit'); this.note('Paso quitado del borrador. Falta Guardar.');
                }), item('[Volver]',back)];
                case 'letters': return [...s.slots.flatMap((slot,id) => slot ? [item(`${letters[id]} ${slot.temp}C ${pad(slot.hours)}h`, () => this.chooseLetter(id))] : []), item('[Volver]',back)];
                case 'review': {
                    const steps = this.resolve(this.context.id);
                    return [item(`Elegir ${pname(this.context.id)}`, () => this.selectProgram()), item(`Total: ${steps.reduce((n,v) => n+v.hours,0)}h`, () => {}), ...steps.map((v,i) => item(`${pad(i+1)} ${letters[v.id]} ${v.temp}C ${pad(v.hours)}h`, () => {})), item('[Volver]',back)];
                }
                case 'execution': {
                    const r = s.run, passed = r.steps.slice(0,r.index).reduce((n,v) => n+v.hours*3600,0)+r.elapsed;
                    const total = r.steps.reduce((n,v) => n+v.hours*3600,0);
                    return [item(this.state.names[r.source]?`${pname(r.source)} ${this.state.names[r.source]} ${pad(r.index+1)}/${pad(r.steps.length)}`:`${pname(r.source)} ${pad(r.index+1)}/${pad(r.steps.length)} ${letters[r.steps[r.index].id]}`, () => {}), item(`Paso: ${duration(r.elapsed)}`, () => {}), item(`Pas: ${duration(passed)}`, () => {}), item(`Res: ${duration(total-passed,true)}`, () => {}), item('Sin contar esperas', () => {}), ...r.steps.map((v,i) => item(`${pad(i+1)} ${letters[v.id]} ${v.temp}C ${pad(v.hours)}h`, () => {})), item('[Volver]',back)];
                }
                case 'config': return [item('Reloj RTC', () => this.openClock()), item('WiFi', () => this.open('wifi',{},1)), item('PID-Autotune',()=>{ this.controlDraft=this.tuner.state==='Ready' && s.control.mode===0?1:s.control.mode; this.tuneTarget=clamp(s.run.temp,30,75); this.open('ssr'); }), item('Tiempo', () => this.open('timeMode',{},s.timeView)), item('Ayuda', () => this.open('help',{ topic:'config',offset:0 })), item('Volver',back)];
                case 'ssr': return [
                    item(this.controlLabel(),()=>this.open('controlModes',{},this.controlDraft)),
                    item(`Objetivo tune: ${pad(this.editing?.kind==='tuneTarget'?this.editing.value:this.tuneTarget)}C`,()=>this.edit('tuneTarget',this.tuneTarget,30,75)),
                    item('Iniciar autotune',()=>this.confirm(`AUTOTUNE A ${pad(this.tuneTarget)}C?`,'Sin horas; max 45min',()=>this.startAutotune())),
                    item('[Guardar control]',()=>this.saveControl()),
                    item('Cancelar / parar',()=>{ if(this.tuner.running() || this.cooling) this.stop(); else this.note('No hay autotune ni enfriamiento para cancelar.',true); }),
                    item('Ver parametros',()=>this.open('controlInfo')),item('[Volver]',back)
                ];
                case 'controlModes': return ['Histeresis','PI','PID','[Volver]'].map((label,id)=>item(label,()=>{ if(id<3) this.controlDraft=id; this.back(); }));
                case 'controlInfo': return [item('[Volver]',back)];
                case 'help': return [item('[Volver]',back)];
                case 'timeMode': return ['Transcurrido','Cuenta regresiva','Hora de finalizacion','[Volver]'].map((label,id) => item(label, () => { if (id<3) { s.timeView=id; if(this.persist()) this.note('Modo de tiempo guardado en el navegador.'); } this.back(); }));
                case 'wifi': return [item(this.apUntil > this.wall ? '[Cerrar AP]' : '[Config.]', () => { this.apUntil = this.apUntil > this.wall ? 0 : this.wall+300; this.note(this.apUntil ? 'AP simulado abierto durante 5 minutos. No se creó ninguna red real.' : 'AP simulado cerrado.'); }), item('[Volver]',back)];
                case 'clock': return [
                    ...['hour','minute','day','month','year'].map((key,i) => item(key, () => this.edit(`clock:${key}`,this.clockDraft[key],[0,0,1,1,2024][i],[23,59,this.daysInMonth(this.clockDraft.year,this.clockDraft.month),12,2098][i]))),
                    item('[Guardar]', () => this.saveClock()), item('[Volver]',back)
                ];
                case 'confirm': return [item('[No]',back), item('[Si]', () => this.context.accept())];
                default: return [];
            }
        }
        edit(kind,value,low,high) { this.editing = { kind,value,low,high }; }
        rotate(delta) {
            this.observeFinish();
            const waking=this.reading || this.finish || (this.finishPending && this.page==='main' && !this.editing);
            this.finish=this.finishPending=false;
            this.reading=false; this.interacted=this.readingSince=this.wall;
            if(waking) return;
            if(this.page === 'help') { this.context.offset = clamp(this.context.offset + delta,0,Math.max(0,this.helpContent(this.context.topic).length-4)); return; }
            if(this.editing) { this.editing.value = clamp(this.editing.value+delta,this.editing.low,this.editing.high); return; }
            const length = this.items().length;
            this.focus = (this.focus + delta % length + length) % length;
        }
        press() {
            this.observeFinish();
            const waking=this.reading || this.finish || (this.finishPending && this.page==='main' && !this.editing);
            this.finish=this.finishPending=false;
            this.reading=false; this.interacted=this.readingSince=this.wall;
            if(waking) return;
            if(this.editing) return this.commitEdit();
            const selected = this.items()[this.focus];
            if(selected) selected.action();
        }
        commitEdit() {
            const e = this.editing; this.editing = null;
            if(e.kind==='temp') this.regulator.reset(Math.round(this.sim*1000));
            if(e.kind === 'tuneTarget') this.tuneTarget=e.value;
            else if(e.kind === 'slotTemp') this.slotDraft.temp = e.value;
            else if(e.kind === 'slotHours') this.slotDraft.hours = e.value;
            else if(e.kind.startsWith('clock:')) {
                this.clockDraft[e.kind.split(':')[1]] = e.value;
                this.clockDraft.day = Math.min(this.clockDraft.day,this.daysInMonth(this.clockDraft.year,this.clockDraft.month));
            } else {
                const key = e.kind === 'temp' ? 'temp' : 'hours';
                this.state.manual[key] = e.value;
                if(this.state.run.kind === 'manual') this.state.run[key] = e.value;
                this.control(0);
                if(this.persist()) this.note('Ajuste manual guardado; el contador conserva su valor.');
            }
        }
        mainPress(key) {
            if(this.tuner.running() && ['temp','hours'].includes(key)) return;
            if(key === 'temp') this.edit('temp',this.state.manual.temp,20,80);
            if(key === 'hours') this.edit('hours',this.state.manual.hours,1,99);
            if(key === 'config') this.open('config');
            if(key === 'mode') this.openPicker();
            if(key === 'start') {
                if(this.state.run.phase==='SensorFault' && !this.cooling) return;
                if(active(this.state.run.phase) || this.cooling || this.tuner.running()) this.confirm('DETENER EL HORNO?','Se cancela el ciclo',() => this.stop());
                else if(fault(this.state.run.phase)) this.confirm('RECONOCER ERROR?',this.state.run.phase==='SystemFault'?'Queda PARADO si OK':'Sensor fresco y <83C',() => this.acknowledge());
                else this.start();
            }
        }
        confirm(title,subtitle,accept) { this.open('confirm',{ title,subtitle,accept }); }
        saveSlot() {
            if(this.tuner.running()) { this.note('Sintonizando: solo consultas y PARAR.',true); return; }
            const d = this.slotDraft;
            this.state.slots[d.id] = { temp:d.temp, hours:d.hours };
            if(this.persist()) { this.slotDraft=null; this.back(); this.note(`Subprograma ${letters[d.id]} guardado: ${d.hours} h a ${d.temp} °C.`); }
        }
        deleteSlot(id) {
            if(this.tuner.running()) { this.note('Sintonizando: solo consultas y PARAR.',true); return; }
            const used = this.state.programs.findIndex(p => p && p.includes(id));
            if(used >= 0) { this.back(); this.note(`No se puede borrar ${letters[id]}: usado en ${pname(used)}.`,true); return; }
            this.state.slots[id] = null;
            if(this.persist()) { this.returnTo('slots'); this.slotDraft=null; this.note(`Subprograma ${letters[id]} borrado de la memoria simulada.`); }
        }
        editProgram(id) { this.programDraft = { id, steps:clone(this.state.programs[id] || []), dirty:false }; this.open('programEdit'); }
        pickLetter(operation,index=0) {
            if(!this.state.slots.some(Boolean)) { this.note('Creá un subprograma antes de agregar pasos.',true); return; }
            if(operation !== 'change' && this.programDraft.steps.length >= 20) { this.note('Máximo: 20 pasos por programa.',true); return; }
            this.open('letters',{ operation,index });
        }
        chooseLetter(id) {
            const {operation,index} = this.context, d = this.programDraft;
            if(operation === 'append') d.steps.push(id);
            else if(operation === 'insert') d.steps.splice(index,0,id);
            else d.steps[index]=id;
            d.dirty=true;
            this.returnTo('programEdit');
            this.focus = operation === 'append' ? d.steps.length : Math.min(index,d.steps.length-1);
            this.note(`Letra ${letters[id]} agregada al borrador. Elegí Guardar para conservar el programa.`);
        }
        saveProgram() {
            if(this.tuner.running()) { this.note('Sintonizando: solo consultas y PARAR.',true); return; }
            const d = this.programDraft;
            if(!d.steps.length) { this.note('Un programa necesita al menos un paso.',true); return; }
            this.state.programs[d.id] = clone(d.steps);
            if(this.persist()) { this.programDraft=null; this.back(); this.note(`${pname(d.id)} guardado: ${d.steps.map(i => letters[i]).join('-')}. Todavía no se inició.`); }
        }
        deleteProgram(id) {
            if(this.tuner.running()) { this.note('Sintonizando: solo consultas y PARAR.',true); return; }
            if(this.state.selected === id || (active(this.state.run.phase) && this.state.run.source === id)) { this.back(); this.note('Programa seleccionado o activo. Volvé a manual antes de borrarlo.',true); return; }
            this.state.programs[id]=null;
            this.state.names[id]='';
            if(this.persist()) { this.returnTo('programs'); this.note(`${pname(id)} borrado de la memoria simulada.`); }
        }
        selectManual() {
            if(this.tuner.running() || active(this.state.run.phase) || fault(this.state.run.phase)) { this.note('Detené o reconocé la falla antes de cambiar el modo.',true); return; }
            this.state.selected=null;
            this.state.run={ phase:'Idle',kind:'manual',...clone(this.state.manual),elapsed:0,steps:[],index:0,source:null,wait:null };
            if(this.persist()) { this.home('mode'); this.note('Modo manual seleccionado. Conserva sus últimos ajustes.'); }
        }
        selectProgram() {
            if(this.tuner.running() || active(this.state.run.phase) || fault(this.state.run.phase)) { this.note('No se puede cambiar el programa durante un ciclo o falla.',true); return; }
            const id=this.context.id, steps=this.resolve(id);
            if(JSON.stringify(steps) !== this.context.fingerprint) { this.note('La receta cambió. Volvé a revisar el programa.',true); return; }
            this.state.selected=id;
            this.state.run={phase:'Idle',kind:'program',temp:steps[0].temp,hours:steps[0].hours,elapsed:0,steps:clone(steps),index:0,source:id,wait:null};
            if(this.persist()) { this.home('start'); this.note(`${pname(id)} seleccionado. Pulsá INICIO para comenzar.`); }
        }
        start() {
            if(this.tuner.running() || fault(this.state.run.phase) || active(this.state.run.phase) || !Number.isFinite(this.actual) || this.actual >= 85) { this.note('Inicio rechazado por estado o temperatura.',true); return; }
            this.cooling=false; this.regulator.reset(Math.round(this.sim*1000));
            if(this.isCombined()) {
                const steps=this.selectedSteps();
                this.state.run={phase:'Preheat',kind:'program',temp:steps[0].temp,hours:steps[0].hours,elapsed:0,steps:clone(steps),index:0,source:this.state.selected,wait:null};
            } else this.state.run={phase:'Preheat',kind:'manual',...clone(this.state.manual),elapsed:0,steps:[],index:0,source:null,wait:'up'};
            this.readingSince=this.wall; this.reading=false; this.observedActive=true;
            this.finish=this.finishPending=false; this.finishPreviousPhase='Preheat';
            this.recovering=false; this.waitDirection();
            if(this.persist()) {
                this.control(0);
                if(!fault(this.state.run.phase)) this.note(this.isCombined() ? `${pname(this.state.selected)} iniciado. Se congelaron los valores de todos sus pasos.` : 'Ciclo manual iniciado.');
            }
        }
        waitDirection() {
            const r=this.state.run;
            r.wait=r.kind==='manual' ? 'up' : this.actual > r.temp ? 'down' : 'up';
            this.demand=r.wait==='up' && this.actual < r.temp;
        }
        stop() { this.tuner.abort(); this.regulator.reset(Math.round(this.sim*1000)); if(!fault(this.state.run.phase)) this.state.run.phase='Idle'; this.cooling=false; this.fan=false; this.output(false); if(this.persist()) { this.home('start'); this.note('Ciclo y ventilacion detenidos. Otro INICIO comienza desde el principio.'); } }
        acknowledge() {
            const r=this.state.run;
            if(!['Overheat','SystemFault'].includes(r.phase) || !Number.isFinite(this.actual) || this.actual>=83) { this.back(); this.note('RESET rechazado: revisá el diagnóstico y la lectura del sensor.',true); return; }
            r.phase='Idle'; this.cooling=false; this.fan=false; this.output(false);
            if(this.persist()) { this.home('start'); this.note('Falla reconocida. Queda PARADO; requiere un nuevo INICIO.'); }
        }
        setTemperature(t) { this.actual=t; this.control(0); }
        controlLabel() {
            const pending=this.tuner.state==='Ready' || this.controlDraft!==this.state.control.mode;
            const calibrated=ssr.calibrated(this.tuner.state==='Ready'?this.tuner.result:this.state.control);
            if(this.controlDraft===0) return pending?'HIST. Sin Guardar':'Histeresis';
            return `${ssr.names[this.controlDraft]} ${!calibrated?'Sin Calibrar':pending?'Sin Guardar':'Calibrado'}`;
        }
        startAutotune() {
            if(active(this.state.run.phase) || fault(this.state.run.phase) || this.cooling || !this.tuner.start(Math.round(this.sim*1000),this.actual,this.tuneTarget)) { this.back(); this.note('Autotune rechazado: parado, sensor valido y objetivo al menos 2 C por encima.',true); return; }
            if(this.persist()) { this.home('start'); this.note('Autotune simulado: maximo 45 min; no cuenta horas. PARAR cancela.'); }
        }
        saveControl() {
            if(active(this.state.run.phase) || fault(this.state.run.phase) || this.tuner.running()) { this.note('Guardar rechazado: requiere ciclo y autotune inactivos.',true); return; }
            const candidate={...(this.tuner.state==='Ready'?this.tuner.result:this.state.control),mode:this.controlDraft};
            if(!ssr.valid(candidate)) { this.note('Falta calibracion: completar autotune y Guardar.',true); return; }
            this.state.control=candidate;
            if(this.persist()) { this.tuner.state='Saved'; this.regulator.reset(Math.round(this.sim*1000)); this.note('Control guardado. No inicia un ciclo.'); }
        }
        beginCooldown() {
            this.regulator.reset(Math.round(this.sim*1000));
            this.cooling=true; this.cooldownSince=this.sim;
            this.cooldownLowSince=null; this.lastVentilation=this.sim;
        }
        control(seconds) {
            if(!ssr.valid(this.state.control)) { this.state.run.phase='StorageFault'; this.output(false); this.fan=false; this.tuner.abort(); return; }
            const wasTuning=this.tuner.running();
            const valid=Number.isFinite(this.actual) && this.actual>=-30 && this.actual<=125;
            if(!valid) {
                if(!fault(this.state.run.phase)) { this.state.run.phase='SensorFault'; this.persist(); }
                this.output(false);
            } else {
                if(this.state.run.phase==='SensorFault') { this.state.run.phase='Idle'; this.persist(); this.note('Sensor recuperado automáticamente. El horno vuelve a PARADO; no inicia un ciclo.'); }
                if(!wasTuning) this.controlTemperature(seconds);
            }
            if(wasTuning) {
                if(!valid) this.tuner.abort('Sensor');
                if(this.actual>=85) { this.state.run.phase='Overheat'; this.tuner.abort('Limit'); this.persist(); }
                this.output(this.tuner.update(Math.round(this.sim*1000),this.actual));
                if(!this.tuner.running() && !fault(this.state.run.phase)) { if(this.page==='main') this.focus=this.mainItems().indexOf('start'); this.beginCooldown(); this.note(`Autotune: ${ssr.tuneNames[this.tuner.state]}. Revise y GUARDE en CFG > PID-Autotune.`); }
            }
            if(['Overheat','StorageFault','SystemFault'].includes(this.state.run.phase)) { this.cooling=false; this.tuner.abort(); }
            if(this.cooling) {
                if(this.sim-this.lastVentilation>3) this.cooldownLowSince=null;
                if(!valid || this.actual>35) this.cooldownLowSince=null;
                else if(this.cooldownLowSince===null) this.cooldownLowSince=this.sim;
                if(this.sim-this.cooldownSince>=1200 || (this.cooldownLowSince!==null && this.sim-this.cooldownLowSince>=30)) {
                    const timedOut=this.sim-this.cooldownSince>=1200;
                    this.cooling=false;
                    this.note(timedOut?'Enfriamiento: máximo de 20 min alcanzado; no confirma temperatura.':'Enfriamiento terminado por temperatura. Ventilador OFF.');
                }
            }
            this.lastVentilation=this.sim;
            this.fan=this.cooling || ((active(this.state.run.phase) || this.tuner.running()) && valid);
        }
        controlTemperature(seconds) {
            const r=this.state.run;
            if(this.actual>=85) {
                if(!fault(r.phase) || r.phase==='SensorFault') { r.phase='Overheat'; this.output(false); this.persist(); this.note('Sobretemperatura simulada: salida OFF, falla enclavada. Bajá a menos de 83 °C y hacé RESET local.',true); }
                return;
            }
            if(!active(r.phase)) { this.output(false); return; }
            if(this.recovering) { this.recovering=false; if(r.phase==='Preheat') this.waitDirection(); seconds=0; }
            if(r.phase==='Running') {
                r.elapsed=Math.min(r.hours*3600,r.elapsed+seconds);
                if(r.elapsed>=r.hours*3600) {
                    this.output(false);
                    if(r.kind==='program' && r.index+1<r.steps.length) {
                        r.index++; const next=r.steps[r.index]; r.temp=next.temp; r.hours=next.hours; r.elapsed=0; r.phase='Preheat'; this.regulator.reset(Math.round(this.sim*1000)); this.waitDirection();
                        if(this.persist()) this.note(`${pname(r.source)}: paso ${r.index+1}/${r.steps.length}, ${letters[next.id]} a ${next.temp} °C.`);
                    } else { r.phase='Done'; this.beginCooldown(); if(this.persist()) this.note('Ciclo finalizado. Resistencia OFF; ventilador enfriando hasta 35 °C durante 30 s o máximo 20 min.'); return; }
                }
            }
            if(!active(r.phase)) { this.output(false); return; }
            if(r.phase==='Preheat' && ((r.wait==='down' && this.actual<=r.temp) || (r.wait==='up' && this.actual>=r.temp))) { r.phase='Running'; r.elapsed=0; this.persist(); }
            if(!active(r.phase)) { this.output(false); return; }
            if(r.phase==='Preheat' && r.wait==='down') { this.regulator.reset(Math.round(this.sim*1000)); this.demand=false; this.output(false); return; }
            if(this.state.control.mode && ssr.calibrated(this.state.control)) { this.output(this.regulator.update(Math.round(this.sim*1000),this.actual,r.temp,this.state.control)); return; }
            if(this.actual>=r.temp+2) this.demand=false;
            else if(this.actual<=r.temp-2 || (r.phase==='Preheat' && this.actual<r.temp)) this.demand=true;
            if(!this.demand) this.output(false);
            else if(this.relay || this.sim-this.lastOff>=10) this.output(true);
        }
        tick(realSeconds,rate=1) {
            this.wall+=realSeconds;
            let remaining=realSeconds*rate;
            if(this.tuner.running() || this.state.control.mode) {
                while(remaining>0) { const dt=Math.min(1,remaining); this.sim+=dt; this.control(dt); remaining-=dt; }
            } else { this.sim+=remaining; this.control(remaining); }
            if(active(this.state.run.phase) && this.sim-(this.checkpoint || 0)>=30) { this.checkpoint=this.sim; this.persist(); }
            const timeout=this.timeout();
            if(this.pauseTimeout) this.interacted=this.wall;
            if(timeout && this.wall-this.interacted>=timeout) {
                const wasSecondary=this.page!=='main';
                if(wasSecondary) {
                    const origin=this.stack.find(entry=>entry.page==='main');
                    this.home(origin ? this.mainItems()[origin.focus] : 'mode');
                } else this.editing=null;
                this.note('Timeout: se descartó el borrador sin guardar ni detener el ciclo.');
            }
            this.syncReading();
        }
        observeFinish() {
            const phase=this.state.run.phase;
            if(phase==='Done' && active(this.finishPreviousPhase)) this.finishPending=true;
            this.finishPreviousPhase=phase;
            if(phase!=='Done' || !Number.isFinite(this.actual) || this.actual>=85 || this.tuner.running()) this.finishPending=false;
        }
        syncReading() {
            this.observeFinish();
            this.finish=this.finishPending && this.page==='main' && !this.editing;
            const running=active(this.state.run.phase);
            if(!running || !this.observedActive) this.readingSince=this.wall;
            this.observedActive=running;
            this.reading=running && this.page==='main' && !this.editing && Number.isFinite(this.actual) &&
                this.actual>=-55 && this.actual<85 && this.wall-this.readingSince>=30;
        }
        timeout() {
            if(this.page==='main') return this.editing?30:0;
            if(this.page==='ssr' || this.stack.some(entry=>entry.page==='ssr')) return 15;
            const origin=this.stack.find(entry=>entry.page==='main');
            return origin && this.mainItems()[origin.focus]==='mode' ? 20 : 5;
        }
        advanceHour() { if(this.tuner.running() || this.state.control.mode) { this.tick(0,1); this.note('Usá la velocidad del contador para PI/PID/autotune; conserva conversiones simuladas.',true); return; } this.sim+=3600; this.control(3600); this.persist(); if(this.state.run.phase==='Preheat') this.note('Sigue esperando temperatura: no se contó esa hora.'); }
        clockDate() { return new Date(Date.now()+this.state.clockOffset-3*3600*1000); }
        clock() { if(!this.state.rtcValid) return '--:--'; const d=this.clockDate(); return `${d.getUTCHours()}:${pad(d.getUTCMinutes())}`; }
        daysInMonth(year,month) { return new Date(Date.UTC(year,month,0)).getUTCDate(); }
        openClock() {
            const d=this.clockDate();
            this.clockDraft={year:d.getUTCFullYear(),month:d.getUTCMonth()+1,day:d.getUTCDate(),hour:d.getUTCHours(),minute:d.getUTCMinutes()};
            this.open('clock');
        }
        saveClock() {
            if(this.tuner.running()) { this.note('Sintonizando: solo consultas y PARAR.',true); return; }
            const d=this.clockDraft;
            this.state.clockOffset=Date.UTC(d.year,d.month-1,d.day,d.hour+3,d.minute)-Date.now();
            this.state.rtcManual=true; this.state.rtcValid=true;
            if(this.persist()) { this.back(); this.note('Reloj simulado guardado. No cambió el contador del ciclo.'); }
        }
        loadExample() {
            this.state=defaults();
            this.state.slots[0]={temp:80,hours:2}; this.state.slots[1]={temp:50,hours:3}; this.state.slots[2]={temp:60,hours:4}; this.state.programs[0]=[0,1,0,2];
            this.recovering=false; this.demand=false; this.cooling=false; this.fan=false; this.tuner=new ssr.Tuner(); this.regulator.reset(Math.round(this.sim*1000)); this.output(false); this.home();
            if(this.persist()) this.note('Ejemplo guardado: A 2h/80°C, B 3h/50°C, C 4h/60°C; P01 A-B-A-C. Seleccionalo desde PRG.');
        }
        clear() { this.state=defaults(); this.actual=25; this.recovering=false; this.demand=false; this.cooling=false; this.fan=false; this.tuner=new ssr.Tuner(); this.regulator.reset(Math.round(this.sim*1000)); this.output(false); this.home('temp'); if(this.persist()) this.note('Memoria simulada vacía. Creá A, B y C desde PRG > Biblioteca > Subprogramas.'); }
        timeText(settings) {
            const r=this.state.run, elapsed=(active(r.phase) || r.phase==='Done') ? r.elapsed : 0;
            const left=Math.max(0,settings.hours*3600-elapsed);
            if(this.state.timeView===0) return `Pas:${duration(elapsed)}`;
            if(this.state.timeView===1) return `Res:${duration(left,true)}`;
            if(r.phase!=='Running' || !this.state.rtcValid || (r.kind==='program' && r.index!==r.steps.length-1)) return 'Fin:--:--';
            const now=this.clockDate(), end=new Date(now.getTime()+Math.ceil(left)*1000);
            const days=Math.floor(end.getTime()/86400000)-Math.floor(now.getTime()/86400000);
            return `${days ? `F+${Math.min(9,days)}:` : 'Fin:'}${end.getUTCHours()}:${pad(end.getUTCMinutes())}`;
        }
        view() {
            this.syncReading();
            const rows=Array.from({length:4},()=>Array(20).fill(' '));
            const inverse=Array(80).fill(false);
            const put=(row,col,text,width=20-col) => { for(let i=0;i<width && col+i<20;i++) rows[row][col+i]=text[i] || ' '; };
            let cursor=null, selected=null;
            const items=this.items(); this.focus=Math.max(0,Math.min(this.focus,items.length-1));
            const s=this.state;
            if(this.finish) {
                largeTemperature.drawFinish(rows);
            } else if(this.reading) {
                const r=s.run, config=this.settings(), time=this.timeText(config);
                largeTemperature.draw(this.actual,rows);
                put(2,0,this.isCombined()?`${pname(s.selected)} ${letters[r.steps[r.index].id]}${pad(r.index+1)}/${pad(r.steps.length)} ${pad(config.temp)}C ${pad(config.hours)}h`:`MAN Obj${pad(config.temp)}C ${pad(config.hours)}h`,19);
                put(2,19,this.apUntil>this.wall?'A':s.wifi?'▥':'-');
                put(3,0,time.slice(0,3),3); put(3,4,time.slice(4),5);
                put(3,10,r.phase==='Running'?'MANT':!this.isCombined()?'CAL':r.wait==='down'?'BAJA':'SUBE',4);
                const clock=this.clock(); put(3,20-clock.length,clock);
            } else if(this.page==='main') {
                const config=this.settings(), combined=this.isCombined();
                const r=s.run;
                const temp=this.editing?.kind==='temp' ? this.editing.value : config.temp;
                const hours=this.editing?.kind==='hours' ? this.editing.value : config.hours;
                const actual=(this.actual < -9.9 || this.actual >= 99.95 ? this.actual.toFixed(0) : this.actual.toFixed(1)).padStart(4);
                if(combined) {
                    const steps=active(r.phase) || r.phase==='Done' || fault(r.phase) ? r.steps : this.selectedSteps();
                    const index=active(r.phase) || r.phase==='Done' || fault(r.phase) ? r.index : 0;
                    put(0,0,`Real${actual}C ${letters[steps[index]?.id || 0]}${pad(index+1)}/${pad(steps.length)} ${pad(temp)}C`);
                } else { put(0,0,`Real ${actual}C`); put(0,12,`Obj ${pad(temp)}C`); }
                put(1,12,`Dur ${pad(hours)}h`);
                const time=this.timeText(config);
                put(1,0,time.slice(0,3),3); put(1,5,time.slice(4),5);
                if(this.tuner.running()) { put(0,0,`Real ${actual}C`,20); put(0,12,`Obj ${pad(this.tuner.target)}C`); put(1,0,`AUTOTUNE ${pad(Math.floor((this.sim*1000-this.tuner.since)/60000))}:${pad(Math.floor((this.sim*1000-this.tuner.since)/1000)%60)}`,20); }
                put(2,0,r.phase==='SensorFault' && !this.cooling ? '[ESPERE]' : active(r.phase) || this.cooling || this.tuner.running() ? '[PARAR ]' : fault(r.phase) ? '[RESET ]' : '[INICIO]',8);
                put(2,8,'[CFG]',5); put(2,13,`[${combined && active(r.phase) ? pname(s.selected) : 'PRG'}]`,5);
                put(2,19,this.apUntil>this.wall ? 'A' : s.wifi ? '▥' : '-');
                const state=this.tuner.running() ? 'SINTONIZANDO' : this.cooling && !fault(r.phase) ? 'ENFRIANDO' : r.phase==='Preheat' && r.kind==='program' ? 'ESPERA TEMP' : r.phase==='SensorFault' ? (Number.isFinite(this.actual) ? 'REVISANDO' : 'ERROR SENSOR') : phases[r.phase];
                put(3,0,combined && !active(r.phase) && !fault(r.phase) && !this.tuner.running() ? `${pname(s.selected)} ${state}` : state,14);
                const clock=this.clock(); put(3,20-clock.length,clock);
                const fields={temp:[0,15],hours:[1,15],start:[2,0],config:[2,8],mode:[2,13]};
                selected=fields[this.mainItems()[this.focus]];
                if(this.editing) cursor={row:this.editing.kind==='temp'?0:1,col:16,blink:true};
            } else if(this.page==='slotEdit' && this.focus<4) {
                const d=this.slotDraft;
                put(0,0,`SUBPROGRAMA ${letters[d.id]}`);
                put(1,1,`Temperatura: ${this.editing?.kind==='slotTemp'?this.editing.value:d.temp}C`);
                put(2,1,`Horas:       ${pad(this.editing?.kind==='slotHours'?this.editing.value:d.hours)}h`);
                put(3,0,'[Guardar]   [Volver]');
                selected=[[1,0],[2,0],[3,0],[3,12]][this.focus];
                if(this.editing) cursor={row:this.focus+1,col:14,blink:true};
            } else if(this.page==='config') {
                put(0,1,'Reloj RTC'); put(1,1,'WiFi'); put(2,1,'PID-Autotune'); put(3,1,'Tiempo');
                const version='v2.0.17'; put(1,20-version.length,version); put(2,15,'Ayuda'); put(3,14,'Volver');
                selected=[[0,0],[1,0],[2,0],[3,0],[2,14],[3,13]][this.focus];
            } else if(this.page==='controlInfo') {
                const calibration=this.tuner.state==='Ready'?this.tuner.result:s.control, preview={...calibration,mode:this.controlDraft};
                put(0,0,this.tuner.state==='None' && ssr.calibrated(s.control)?'CONTROL CALIBRADO':ssr.tuneNames[this.tuner.state]);
                if(ssr.calibrated(calibration)) { const g=ssr.gains(preview); put(1,0,`${ssr.names[preview.mode]} Kp ${g.kp.toFixed(2)}`); put(2,0,`Ti ${g.ti.toFixed(0)}s Td ${g.td.toFixed(1)}s`); }
                else put(1,0,'SIN CALIBRACION');
                put(3,0,`SSR ${this.regulator.power.toFixed(0)}% ${calibration.temperature}C 2s`);
            } else if(this.page==='help') {
                const lines=this.helpContent(this.context.topic);
                for(let row=0;row<4;row++) {
                    const line=lines[this.context.offset+row];
                    put(row,0,line ? line.text : '');
                    if(line) line.inverse.forEach((marked,col)=>{ inverse[row*20+col]=marked; });
                }
            } else if(this.page==='timeMode') {
                items.forEach((v,i)=>put(i,0,v.label)); cursor={row:this.focus,col:0,underline:true};
            } else if(this.page==='wifi') {
                const ap=this.apUntil>this.wall;
                put(0,0,ap?'WIFI: CONFIGURANDO':'WIFI: ESTADO'); put(1,0,ap?'AP: Horno-Setup':s.wifi?'Red: CONECTADO':'Red: SIN CONEXION');
                put(2,0,ap?'IP: 192.168.4.1':s.wifi?'IP: 192.168.1.123':'IP: --'); put(3,0,`${items[0].label.padEnd(12)}[Volver]`);
                selected=[3,this.focus?12:0];
            } else if(this.page==='confirm') {
                put(0,0,this.context.title); put(1,0,this.context.subtitle); put(2,0,'[No]          [Si]'); selected=[2,this.focus?14:0];
            } else if(this.page==='clock') {
                const d=clone(this.clockDraft);
                if(this.editing) d[this.editing.kind.split(':')[1]]=this.editing.value;
                put(0,0,'RELOJ (24 HORAS)'); put(1,0,`Fecha:${pad(d.day)}/${pad(d.month)}/${d.year}`); put(2,0,`Hora:${pad(d.hour)}:${pad(d.minute)}`); put(3,0,'[Guardar]   [Volver]');
                const fields=[[2,5],[2,8],[1,6],[1,9],[1,12],[3,0],[3,12]], f=fields[this.focus];
                selected=[f[0],f[1]-(this.focus<5?1:0)];
                if(this.editing) cursor={row:f[0],col:f[1],blink:true};
            } else {
                const title=this.page==='programDetail' || this.page==='review' ? this.programLabel(this.context.id,20) : this.page==='picker' ? active(s.run.phase)?'CICLO EN MARCHA':fault(s.run.phase)?'HORNO BLOQUEADO':this.pickerPrograms().length?'ELEGIR PROGRAMA':'SIN PROGRAMAS' : null;
                const available=title?3:4, first=Math.max(0,this.focus-available+1);
                if(title) put(0,0,title);
                for(let i=0;i<available;i++) if(items[first+i]) put(i+(title?1:0),1,items[first+i].label,19);
                selected=[this.focus-first+(title?1:0),0];
                if(this.page==='ssr' && this.editing) cursor={row:1,col:16,blink:true};
            }
            if(selected) rows[selected[0]][selected[1]]='>';
            const timeout=this.timeout();
            return { rows:rows.map(row=>row.join('')),inverse,cursor,reading:this.reading,finish:this.finish,timeout,remaining:timeout?Math.max(0,timeout-(this.wall-this.interacted)):0,...this.help() };
        }
        help() {
            if(this.reading) return {title:'Temperatura a distancia',description:'Tras 30 segundos sin actividad, la temperatura real ocupa dos filas. El primer giro o pulsación vuelve a la principal sin ejecutar una acción. CAL: calentando; SUBE/BAJA: espera de programa; MANT: mantenimiento.'};
            const pages={
                main:['Pantalla principal','A la izquierda, lectura real y tiempo; a la derecha, objetivo y duración. PRG abre los programas guardados; Pxx identifica el programa en marcha. El pie indica el programa preparado antes de INICIO.'],
                picker:['Elegir qué programa usar','Elegí un programa guardado por nombre y horas de mantenimiento. Revisá los pasos y pulsá Elegir Pxx; INICIO comienza desde la principal. Biblioteca conserva la creación y edición. Durante un ciclo se permite consultar Ejecución y editar Biblioteca.'],
                mode:['Subprogramas y programas','Primero definí las letras en Subprogramas; después combinalas en Programas. Ayuda Programas explica el recorrido con el encoder.'],
                slots:['Subprogramas A–J','Girá para recorrer las diez letras. Pulsá una posición para crearla o editarla. Los cambios se conservan únicamente al elegir Guardar.'],
                slotEdit:[`Editar ${this.slotDraft?letters[this.slotDraft.id]:''}`,'Pulsá temperatura u horas, girá y pulsá para confirmar el campo. Después elegí Guardar. Volver o 20 segundos sin interacción descartan el borrador.'],
                programs:['Programas P01–P10','Cada programa puede tener hasta veinte pasos y repetir letras. Con uno seleccionado e inactivo aparece Volver a manual; durante la marcha, Ejecución permite consultar la copia activa.'],
                programDetail:[this.context.id!==undefined?pname(this.context.id):'Programa','Seleccionar permite revisar y elegir; Editar pasos modifica la secuencia. Guardar o elegir nunca inicia calor.'],
                programEdit:['Armar la secuencia','Agregar paso permite elegir una letra. Pulsá una fila para cambiarla, insertar antes o quitarla. Al terminar recorré la lista hasta Guardar.'],
                stepActions:['Modificar un paso','Cambiar letra conserva la posición. Insertar antes agrega un paso. Quitar solo cambia el borrador hasta que guardes el programa.'],
                letters:['Elegir subprograma','Se muestran únicamente las letras ya definidas. Girá para elegir y pulsá para agregar al borrador.'],
                review:['Revisar y elegir','Nombre, total de mantenimiento y pasos del programa. Elegir Pxx lo deja preparado; luego INICIO en la principal comienza el ciclo. Volver o timeout no cambian la selección.'],
                execution:['Copia en ejecución','Estos valores se congelaron al iniciar. Editar la biblioteca no modifica esta secuencia. Los totales excluyen las esperas térmicas.'],
                ssr:['PID-Autotune','Elegí modo y Guardar. Sin calibración, Histeresis. Autotune requiere confirmación local y no cuenta horas; su resultado solo se aplica al Guardar.'],
                controlModes:['Modo de control','Histeresis conserva la banda actual; PI y PID requieren una calibración guardada. La selección queda como borrador hasta Guardar control.'],
                controlInfo:['Parámetros','Valores calculados de la calibración. El navegador simula el algoritmo: no calibra ni configura el horno real.'],
                config:['Configuración','Reloj RTC, WiFi, PID-Autotune y Tiempo a la izquierda. Versión en la segunda fila; Ayuda y Volver a la derecha en la tercera y cuarta.'],
                help:['Ayuda del controlador','Girá para desplazar el texto una línea por paso. Pulsá para volver al menú. Cada giro renueva el timeout: 20 segundos en PRG y 5 en CFG.'],
                timeMode:['Presentación del tiempo','En combinado, Pas y Res corresponden al paso actual. Fin solo aparece durante el mantenimiento del último paso. Pulsar guarda la preferencia.'],
                wifi:['WiFi simulado','Este menú reproduce el portal manual y su plazo independiente de cinco minutos. No configura WiFi real.'],
                clock:['Reloj simulado','Hora, minuto, día, mes y año se editan con el encoder. Guardar aplica el conjunto. No modifica el contador del ciclo.'],
                confirm:['Confirmación local','El foco inicial es No. Girá para elegir Sí y pulsá para confirmar. El timeout cancela sin ejecutar la acción.']
            };
            const [title,description]=pages[this.page] || ['',''];
            return { title,description };
        }
    }
    return {Model,defaults,validState,letters,pname,duration,active,fault,sanitizeProgramName};
}));
