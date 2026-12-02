/* Los mismos segmentos CGRAM que Horno/LargeTemperature.h. Sin conexion al equipo. */
(function (root, factory) {
    if (typeof module === 'object' && module.exports) module.exports = factory();
    else root.HornoLargeTemperature = factory();
}(typeof globalThis !== 'undefined' ? globalThis : this, function () {
    'use strict';
    const glyphs = [
        [31,31,31,31,31,31,31,31], [31,31,0,0,0,0,0,0],
        [0,0,0,0,0,0,31,31], [31,31,0,0,0,0,31,31],
        [0,0,0,0,0,0,6,6], [6,9,9,6,0,0,0,0]
    ];
    const digits = [
        [2,3,2,2,4,2], [32,2,32,32,2,32], [5,5,2,2,4,4], [5,5,2,4,4,2],
        [2,4,2,32,32,2], [2,5,5,4,4,2], [2,5,5,2,4,2], [3,3,2,32,32,2],
        [2,5,2,2,4,2], [2,5,2,4,4,2]
    ];
    function draw(actual,rows) {
        if(!Number.isFinite(actual) || actual < -55 || actual > 125) return false;
        const text=actual.toFixed(1);
        const width=[...text].reduce((sum,char)=>sum+(char==='.'?1:3)+1,-1);
        if(width>17) return false;
        rows[0].fill(' '); rows[1].fill(' ');
        let col=Math.floor((17-width)/2);
        for(const char of text) {
            if(char==='.') { rows[1][col]=String.fromCharCode(6); col+=2; }
            else {
                for(let i=0;i<3;i++) {
                    rows[0][col+i]=String.fromCharCode(char==='-'?4:digits[Number(char)][i]);
                    rows[1][col+i]=String.fromCharCode(char==='-'?32:digits[Number(char)][i+3]);
                }
                col+=4;
            }
        }
        rows[0][18]=String.fromCharCode(7); rows[0][19]='C';
        return true;
    }
    function paint(cell,char) {
        const code=char.charCodeAt(0);
        if(cell.dataset.char===String(code)) return;
        cell.dataset.char=code;
        if((code>=2 && code<=7) || char==='▥') {
            const pixels=document.createElement('span'); pixels.className='glyph-pixels';
            const bitmap=char==='▥'?[21,21,10,0,29,16,25,17]:glyphs[code-2];
            for(const row of bitmap) for(let bit=4;bit>=0;bit--) {
                const dot=document.createElement('i');
                if(row & (1<<bit)) dot.className='lit';
                pixels.append(dot);
            }
            cell.replaceChildren(pixels);
        } else cell.textContent=char;
    }
    return {glyphs,digits,draw,paint};
}));
