/* Editor local con vista previa y exportacion; nunca escribe archivos del firmware. */
(function () {
    'use strict';
    const E=window.HornoHelpEditor, $=id=>document.getElementById(id);
    const model=window.mockup.model, draftStorageName='horno.ui.ayudas.v1';
    const originals=Object.fromEntries(['programs','config'].map(key=>[key,E.fromLines(model.defaultHelp(key))]));
    let documents=originals, loadError='';
    try {
        const saved=localStorage.getItem(draftStorageName);
        if(saved) documents=E.importJSON(saved);
    } catch { loadError='No se pudo leer la ayuda guardada. Podés importar una copia o restaurar la ayuda.'; }
    const buffers=Object.fromEntries(['programs','config'].map(key=>[key,new E.Buffer(documents[key])]));
    const input=$('help-input'), highlight=$('help-highlight');
    let topic='programs', offset=0, typingInverse=null, composing=false, beforeInput=null;
    try { if(localStorage.getItem(draftStorageName+'.topic')==='config') topic='config'; } catch {}
    $('help-topic').value=topic;
    const buffer=()=>buffers[topic];
    const allDocuments=()=>Object.fromEntries(Object.entries(buffers).map(([key,b])=>[key,b.document]));
    const previewCells=Array.from({length:80},()=>{
        const cell=document.createElement('span'); cell.className='cell'; cell.setAttribute('aria-hidden','true'); $('help-lcd').append(cell); return cell;
    });
    function status(text,error=false) {
        $('help-save-status').textContent=text;
        $('help-save-status').classList.toggle('error',error);
    }
    function syncModel() {
        for(const key of ['programs','config']) model.setHelpContent(key,E.layout(buffers[key].document));
        window.mockup.render();
    }
    function save() {
        syncModel();
        try { localStorage.setItem(draftStorageName,E.exportJSON(allDocuments())); status('Guardado en este navegador.'); }
        catch { status('No se pudo guardar. Descargá una copia para conservar los cambios.',true); }
    }
    function paintText() {
        const doc=buffer().document, fragment=document.createDocumentFragment();
        let start=0;
        while(start<doc.text.length) {
            const inverse=doc.inverse[start];
            let end=start+1;
            while(end<doc.text.length && doc.inverse[end]===inverse) end++;
            const span=document.createElement('span');
            if(inverse) span.className='inverse';
            span.textContent=doc.text.slice(start,end); fragment.append(span); start=end;
        }
        fragment.append(document.createTextNode(' '));
        highlight.replaceChildren(fragment);
        highlight.scrollTop=input.scrollTop;
    }
    function cursorLine(lines) {
        let row=0;
        for(let i=0;i<lines.length;i++) if(lines[i].start<=input.selectionStart) row=i; else break;
        return row;
    }
    function preview(follow=true) {
        const lines=E.layout(buffer().document), row=cursorLine(lines);
        if(follow && $('help-follow').checked) {
            if(row<offset) offset=row;
            if(row>offset+3) offset=row-3;
        }
        offset=Math.max(0,Math.min(offset,Math.max(0,lines.length-4)));
        for(let i=0;i<80;i++) {
            const line=lines[offset+Math.floor(i/20)], col=i%20;
            previewCells[i].textContent=line?.text[col] || ' ';
            previewCells[i].className='cell'+(line?.inverse[col]?' inverse':'');
        }
        $('help-lcd').setAttribute('aria-label',lines.slice(offset,offset+4).map(line=>line.text).join('. '));
        $('help-window-label').textContent=`Filas ${offset+1}–${Math.min(offset+4,lines.length)} de ${lines.length}`;
        $('help-scroll').max=Math.max(0,lines.length-4); $('help-scroll').value=offset;
        $('help-previous').disabled=offset===0;
        $('help-next').disabled=offset>=lines.length-4;
        $('help-position').textContent=`Fila ${row+1} · ${lines[row].text.length}/20 caracteres`;
        const {text,inverse}=buffer().document;
        const selected=inverse.slice(input.selectionStart,input.selectionEnd).filter((_,i)=>text[input.selectionStart+i]!=='\n');
        const current=selected.length ? selected.every(Boolean)?true:selected.every(v=>!v)?false:null : typingInverse===null ? Boolean(inverse[Math.max(0,input.selectionStart-1)]) : typingInverse;
        $('help-inverse').setAttribute('aria-pressed',String(current===true));
        $('help-normal').setAttribute('aria-pressed',String(current===false));
        $('help-format-state').textContent=current===null?'Selección mixta':current?'Texto invertido':'Texto normal';
        $('help-undo').disabled=!buffer().past.length;
        $('help-redo').disabled=!buffer().future.length;
    }
    function syncInput(selection={start:0,end:0}) {
        const scroll=input.scrollTop;
        input.value=buffer().document.text;
        input.setSelectionRange(Math.min(selection.start,input.value.length),Math.min(selection.end,input.value.length));
        input.scrollTop=scroll;
        paintText(); preview();
    }
    function updateText() {
        if(composing) return;
        try {
            const selection=buffer().replace(input.value,input.selectionStart,input.selectionEnd,typingInverse,beforeInput);
            beforeInput=null;
            if(input.value!==buffer().document.text) input.value=buffer().document.text;
            input.setSelectionRange(selection.start,selection.end);
            paintText(); preview(); save();
            if(selection.normalized) status('Guardado. Tildes y caracteres adaptados al texto ASCII del LCD.');
        } catch(error) { beforeInput=null;syncInput({start:input.selectionStart,end:input.selectionStart}); status(error.message,true); }
    }
    input.addEventListener('input',updateText);
    input.addEventListener('beforeinput',event=>{
        if(!composing || !beforeInput) beforeInput={start:input.selectionStart,end:input.selectionEnd,type:event.inputType};
    });
    input.addEventListener('compositionstart',()=>{composing=true;});
    input.addEventListener('compositionend',()=>{composing=false;updateText();});
    input.addEventListener('scroll',()=>{highlight.scrollTop=input.scrollTop;});
    for(const event of ['select','click','keyup']) input.addEventListener(event,()=>preview());
    function format(inverted) {
        const selection={start:input.selectionStart,end:input.selectionEnd};
        if(selection.start===selection.end) typingInverse=inverted;
        else { buffer().format(selection.start,selection.end,inverted); typingInverse=null; save(); }
        input.focus({preventScroll:true}); syncInput(selection);
    }
    for(const id of ['help-inverse','help-normal','help-undo','help-redo']) $(id).addEventListener('pointerdown',event=>event.preventDefault());
    $('help-inverse').addEventListener('click',()=>format(true));
    $('help-normal').addEventListener('click',()=>format(false));
    function undoRedo(redo) {
        const position=input.selectionStart;
        if(redo?buffer().redo():buffer().undo()) {
            syncInput({start:position,end:position}); save(); input.focus({preventScroll:true});
        }
    }
    $('help-undo').addEventListener('click',()=>undoRedo(false));
    $('help-redo').addEventListener('click',()=>undoRedo(true));
    input.addEventListener('keydown',event=>{
        if((event.ctrlKey || event.metaKey) && ['z','y'].includes(event.key.toLowerCase())) {
            event.preventDefault(); undoRedo(event.key.toLowerCase()==='y' || event.shiftKey);
        }
    });
    $('help-topic').addEventListener('change',event=>{
        topic=event.target.value; offset=0; typingInverse=null; syncInput();
        try { localStorage.setItem(draftStorageName+'.topic',topic); } catch {}
    });
    $('help-scroll').addEventListener('input',event=>{offset=Number(event.target.value);preview(false);});
    $('help-previous').addEventListener('click',()=>{offset--;preview(false);});
    $('help-next').addEventListener('click',()=>{offset++;preview(false);});
    $('help-follow').addEventListener('change',()=>preview());
    function download(name,text,type) {
        const url=URL.createObjectURL(new Blob([text],{type}));
        const a=document.createElement('a'); a.href=url; a.download=name; a.click();
        setTimeout(()=>URL.revokeObjectURL(url),1000);
    }
    $('help-download').addEventListener('click',()=>download('horno-ayudas.json',E.exportJSON(allDocuments()),'application/json'));
    $('help-header').addEventListener('click',()=>download('HelpText.h',E.exportHeader(allDocuments()),'text/plain;charset=utf-8'));
    $('help-import').addEventListener('click',()=>$('help-file').click());
    $('help-file').addEventListener('change',async event=>{
        try {
            const file=event.target.files[0]; if(!file)return;
            if(file.size>1024*1024) throw new Error('El archivo supera el tamaño permitido.');
            const imported=E.importJSON(await file.text());
            for(const key of ['programs','config']) buffers[key].replaceDocument(imported[key]);
            offset=0; typingInverse=null; syncInput(); save(); status('Ayudas importadas. Podés deshacer los cambios en cada ayuda.');
        } catch(error) { status(error.message,true); }
        event.target.value='';
    });
    $('help-restore').addEventListener('click',()=>{
        if(!window.confirm('¿Restaurar el texto original de esta ayuda? Podés deshacer este cambio.')) return;
        buffer().replaceDocument(originals[topic]); offset=0; typingInverse=null; syncInput();save();
    });
    function tab(editor,focus=false) {
        $('help-panel').hidden=!editor; $('simulator-panel').hidden=editor;
        for(const [id,selected] of [['tab-help',editor],['tab-simulator',!editor]]) {
            $(id).setAttribute('aria-selected',String(selected)); $(id).tabIndex=selected?0:-1;
            if(selected && focus) $(id).focus();
        }
        if(editor) preview();
        window.history.replaceState(null,'',editor?'#ayudas':'#simulador');
    }
    $('tab-help').addEventListener('click',()=>tab(true));
    $('tab-simulator').addEventListener('click',()=>tab(false));
    for(const id of ['tab-help','tab-simulator']) $(id).addEventListener('keydown',event=>{
        if(['ArrowLeft','ArrowRight','Home','End'].includes(event.key)) {
            event.preventDefault();
            tab(event.key==='End'?true:event.key==='Home'?false:id==='tab-simulator',true);
        }
    });
    $('help-try').addEventListener('click',()=>{
        syncModel();
        model.home(topic==='programs'?'mode':'config');
        model.press();
        model.focus=topic==='programs'?2:3;
        model.open('help',{topic,offset}); model.interacted=model.wall;
        window.mockup.render();tab(false);$('lcd').focus();
    });
    document.querySelector('.editor-paper').classList.add('ready');
    syncInput();syncModel();
    tab(location.hash==='#ayudas');
    window.addEventListener('hashchange',()=>tab(location.hash==='#ayudas'));
    if(loadError)status(loadError,true);
    window.mockup.helpEditor={buffers,allDocuments,tab,preview};
}());
