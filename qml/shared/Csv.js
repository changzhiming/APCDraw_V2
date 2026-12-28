.pragma library

function encode(rows) {
    return rows.map(function(row) {
        return row.map(function(cell) {
            var text = cell === undefined || cell === null ? '' : String(cell)
            return /[",\r\n]/.test(text) ? '"' + text.replace(/"/g, '""') + '"' : text
        }).join(',')
    }).join('\r\n') + '\r\n'
}

function decode(text) {
    var rows = [], row = [], cell = '', quoted = false
    text = text.replace(/^\uFEFF/, '')
    for(var i = 0; i < text.length; i++) {
        var c = text[i]
        if(quoted) {
            if(c !== '"') cell += c
            else if(text[i + 1] === '"') { cell += c; i++ }
            else quoted = false
        } else if(c === '"') quoted = true
        else if(c === ',') { row.push(cell); cell = '' }
        else if(c === '\n') { row.push(cell); rows.push(row); row = []; cell = '' }
        else if(c !== '\r') cell += c
    }
    if(cell !== '' || row.length) { row.push(cell); rows.push(row) }
    return rows
}
