/* Documento de ayuda y formato por caracter. No depende del DOM ni de Arduino. */
(function (root, factory) {
    if (typeof module === 'object' && module.exports) module.exports = factory();
    else root.HornoHelpEditor = factory();
}(typeof globalThis !== 'undefined' ? globalThis : this, function () {
    'use strict';
    const WIDTH = 20, MAX_LENGTH = 32768;
    const clone = value => JSON.parse(JSON.stringify(value));
    function ascii(text) {
        return String(text).replace(/\r\n?/g,'\n').replace(/\t/g,'    ')
            .replace(/[“”]/g,'"').replace(/[‘’]/g,"'").replace(/[–—]/g,'-')
            .normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/[^\x20-\x7e\n]/g,'');
    }
    function validate(document) {
        return document && typeof document.text === 'string' && document.text.length <= MAX_LENGTH &&
            ascii(document.text) === document.text && Array.isArray(document.inverse) &&
            document.inverse.length === document.text.length &&
            Array.from(document.inverse).every((v,i) => typeof v === 'boolean' && (document.text[i] !== '\n' || !v));
    }
    function layout(document) {
        if (!validate(document)) throw new Error('Ayuda inválida: texto o formato incorrectos.');
        const lines = [];
        let text = '', inverse = [], start = 0;
        const push = () => { lines.push({text,inverse,start}); text=''; inverse=[]; };
        for (let i=0;i<document.text.length;i++) {
            const char=document.text[i];
            if (char==='\n') { push(); start=i+1; continue; }
            if (text.length===WIDTH) { push(); start=i; }
            text+=char; inverse.push(document.inverse[i]);
        }
        push();
        return lines;
    }
    function fromLines(lines) {
        const text=lines.map(line=>line.text).join('\n');
        const inverse=[];
        lines.forEach((line,i)=>{
            if(i) inverse.push(false);
            for(let j=0;j<line.text.length;j++) inverse.push(Boolean(line.inverse[j]));
        });
        const result={text,inverse};
        if(!validate(result)) throw new Error('La ayuda original no es válida.');
        return result;
    }
    class Buffer {
        constructor(document) {
            if(!validate(document)) throw new Error('Documento de ayuda inválido.');
            this.document=clone(document); this.past=[]; this.future=[];
        }
        record() {
            this.past.push(clone(this.document));
            if(this.past.length>100) this.past.shift();
            this.future=[];
        }
        replace(raw,selectionStart=raw.length,selectionEnd=selectionStart,typingInverse=null,before=null) {
            const text=ascii(raw), old=this.document;
            if(text.length>MAX_LENGTH) throw new Error(`Máximo ${MAX_LENGTH} caracteres por ayuda.`);
            let prefix=0, suffix=0;
            while(prefix<old.text.length && prefix<text.length && old.text[prefix]===text[prefix]) prefix++;
            while(suffix<old.text.length-prefix && suffix<text.length-prefix && old.text[old.text.length-1-suffix]===text[text.length-1-suffix]) suffix++;
            if(before && Number.isInteger(before.start) && Number.isInteger(before.end)) {
                let start=before.start, end=before.end;
                if(start===end && text.length<old.text.length && String(before.type).startsWith('delete')) {
                    const amount=old.text.length-text.length;
                    if(selectionStart<start) start-=amount; else end+=amount;
                }
                const added=text.length-old.text.length+end-start;
                if(start>=0 && end>=start && end<=old.text.length && added>=0 &&
                    text.slice(0,start)===old.text.slice(0,start) && text.slice(start+added)===old.text.slice(end)) {
                    prefix=start; suffix=old.text.length-end;
                }
            }
            const inherit=prefix>0 && old.text[prefix-1]!=='\n' ? old.inverse[prefix-1] : false;
            const style=typingInverse===null ? inherit : typingInverse;
            const inserted=text.slice(prefix,text.length-suffix);
            const inverse=[...old.inverse.slice(0,prefix),...Array.from(inserted,c=>c==='\n'?false:style),...old.inverse.slice(old.text.length-suffix)];
            if(text!==old.text || inverse.some((v,i)=>v!==old.inverse[i])) { this.record(); this.document={text,inverse}; }
            return {start:ascii(raw.slice(0,selectionStart)).length,end:ascii(raw.slice(0,selectionEnd)).length,normalized:text!==raw};
        }
        format(start,end,inverted) {
            if(start<0 || end<start || end>this.document.text.length || typeof inverted!=='boolean') throw new Error('Selección inválida.');
            if(start===end) return;
            this.record();
            for(let i=start;i<end;i++) this.document.inverse[i]=this.document.text[i]==='\n'?false:inverted;
        }
        replaceDocument(document) {
            if(!validate(document)) throw new Error('Documento de ayuda inválido.');
            this.record(); this.document=clone(document);
        }
        undo() {
            if(!this.past.length) return false;
            this.future.push(clone(this.document)); this.document=this.past.pop(); return true;
        }
        redo() {
            if(!this.future.length) return false;
            this.past.push(clone(this.document)); this.document=this.future.pop(); return true;
        }
    }
    function exportJSON(documents) {
        if(!validate(documents.programs) || !validate(documents.config)) throw new Error('Ayudas inválidas.');
        return JSON.stringify({schema:1,width:WIDTH,topics:documents},null,2)+'\n';
    }
    function importJSON(text) {
        const result=JSON.parse(text);
        if(result.schema!==1 || result.width!==WIDTH || !result.topics ||
            !validate(result.topics.programs) || !validate(result.topics.config)) throw new Error('Archivo de ayudas incompatible.');
        return clone({programs:result.topics.programs,config:result.topics.config});
    }
    function exportHeader(documents) {
        let result='#pragma once\n// Ayudas exportadas del editor. El LCD destaca nombres en mayusculas.\n';
        for(const [key,name] of [['programs','PROGRAM_HELP'],['config','CONFIG_HELP']]) {
            const lines=layout(documents[key]).map(line=>Array.from(line.text,(c,i)=>line.inverse[i]?c.toUpperCase():c).join(''));
            while(lines.length<4) lines.push('');
            result+=`constexpr const char* ${name}[] = {\n${lines.map(line=>'    '+JSON.stringify(line)).join(',\n')}\n};\n`;
        }
        return result;
    }
    return {WIDTH,MAX_LENGTH,ascii,validate,layout,fromLines,Buffer,exportJSON,importJSON,exportHeader};
}));
