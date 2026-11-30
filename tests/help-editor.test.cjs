const {test}=require('node:test');
const assert=require('node:assert/strict');
const E=require('../mockup/help-editor.js');
const {Model}=require('../mockup/ui.js');
const doc=text=>({text,inverse:Array(text.length).fill(false)});

test('limita filas a 20 sin perder caracteres y respeta Enter, vacíos y salto exacto',()=>{
    const text='0123456789'.repeat(7);
    const lines=E.layout(doc(text));
    assert.deepEqual(lines.map(line=>line.text.length),[20,20,20,10]);
    assert.equal(lines.map(line=>line.text).join(''),text);
    assert.deepEqual(E.layout(doc('X'.repeat(20)+'\nABC\n')).map(line=>line.text),['X'.repeat(20),'ABC','']);
    assert.equal(E.layout(doc(''))[0].text,'');
});

test('formato cruza filas sin consumir columnas y exporta cabecera compatible de cuatro filas mínimo',()=>{
    const buffer=new E.Buffer(doc('abcdefghijklmnopqrstuvwxyz'));
    buffer.format(18,24,true);
    const lines=E.layout(buffer.document);
    assert.equal(lines[0].text.length,20);
    assert.deepEqual(lines[0].inverse.slice(18),[true,true]);
    assert.deepEqual(lines[1].inverse,[true,true,true,true,false,false]);
    const header=E.exportHeader({programs:buffer.document,config:doc('')});
    assert.match(header,/"abcdefghijklmnopqrST"/);
    assert.match(header,/"UVWXyz"/);
    assert.match(header,/CONFIG_HELP\[\] = \{\n    "",\n    "",\n    "",\n    ""\n\};/);
    buffer.format(18,24,false);assert.ok(buffer.document.inverse.every(v=>!v));
});

test('inserción y borrado conservan formato, incluso con letras repetidas',()=>{
    const buffer=new E.Buffer(doc('AAAA'));
    buffer.format(0,1,true);
    buffer.replace('AAAAA',1,1,false,{start:0,end:0,type:'insertText'});
    assert.deepEqual(buffer.document.inverse,[false,true,false,false,false]);
    buffer.replace('AAAA',0,0,null,{start:1,end:1,type:'deleteContentBackward'});
    assert.deepEqual(buffer.document.inverse,[true,false,false,false]);
    buffer.replace('AAAA',1,1,false,{start:0,end:1,type:'insertText'});
    assert.deepEqual(buffer.document.inverse,[false,false,false,false]);
    const another=new E.Buffer({text:'ABCD',inverse:[true,true,true,true]});
    another.replace('ABxyCD',4,4,false,{start:2,end:2,type:'insertText'});
    assert.deepEqual(another.document.inverse,[true,true,false,false,true,true]);
});

test('normaliza ASCII, preserva caret y permite deshacer/rehacer texto y formato',()=>{
    const buffer=new E.Buffer(doc(''));
    const selection=buffer.replace('Configuración ñ',15,15,true);
    assert.equal(buffer.document.text,'Configuracion n');
    assert.equal(selection.start,15);assert.equal(selection.normalized,true);
    buffer.format(0,5,false); assert.equal(buffer.document.inverse[0],false);
    assert.ok(buffer.undo());assert.equal(buffer.document.inverse[0],true);
    assert.ok(buffer.undo());assert.equal(buffer.document.text,'');
    assert.ok(buffer.redo());assert.equal(buffer.document.text,'Configuracion n');
});

test('JSON conserva ambas ayudas y máscaras; rechaza datos incompatibles sin cambiar el documento',()=>{
    const docs={programs:doc('Paso 1'),config:doc('Reloj')};docs.config.inverse.fill(true);
    assert.deepEqual(E.importJSON(E.exportJSON(docs)),docs);
    for(const change of [v=>v.width=21,v=>v.schema=2,v=>v.topics.config.inverse=[1],v=>v.topics.config.text='a'.repeat(E.MAX_LENGTH+1)]) {
        const value=JSON.parse(E.exportJSON(docs));change(value);
        assert.throws(()=>E.importJSON(JSON.stringify(value)));
    }
    const buffer=new E.Buffer(docs.programs);
    assert.throws(()=>buffer.replace('a'.repeat(E.MAX_LENGTH+1)));
    assert.equal(buffer.document.text,'Paso 1');
    assert.equal(E.validate({text:'abc',inverse:Array(3)}),false);
});

test('integra ayuda editable con el simulador, ajusta scroll y conserva estado térmico',()=>{
    const model=new Model(), before=JSON.stringify(model.state);
    const original=model.defaultHelp('config');
    const text=E.fromLines(original);assert.ok(E.validate(text));
    model.open('help',{topic:'config',offset:100});
    const changed=doc('ABC');changed.inverse.fill(true);
    model.setHelpContent('config',E.layout(changed));
    const view=model.view();
    assert.equal(view.rows[0],'ABC'.padEnd(20));
    assert.deepEqual(view.inverse.slice(0,4),[true,true,true,false]);
    assert.equal(model.context.offset,0);
    assert.equal(JSON.stringify(model.state),before);
    assert.deepEqual(model.defaultHelp('config'),original);
});
