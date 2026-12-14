/* SPDX-License-Identifier: GPL-3.0-only */
/* Canonical prefix reader for both built-in data streams. */
typedef struct { unsigned bit; const uint8_t *data; } amb_prefix_reader_t;

static unsigned amb_prefix_bits(amb_prefix_reader_t *r,unsigned count)
{
    unsigned value=0;
    while(count--){
        unsigned i=r->bit++;
        value=(value<<1)|((r->data[i/8]>>(7-(i&7)))&1);
    }
    return value;
}
static unsigned amb_prefix_symbol(amb_prefix_reader_t *r,const uint8_t *table)
{
    const uint8_t *symbols=table+1+*table;
    unsigned code=0;
    for(;;){
        unsigned count=*++table;
        code=2*code+amb_prefix_bits(r,1);
        if(code<count)return symbols[code];
        symbols+=count;code-=count;
    }
}
