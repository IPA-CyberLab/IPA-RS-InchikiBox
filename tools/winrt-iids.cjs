// Emit public WinRT type identifiers, not C or SDK method declarations.
// See Microsoft's WinRT type system, "Parameterized types". UTF-8 and
// UUID bytes use network order, then the first three GUID fields are LE
// in the ABI. The output consists only of pairs of 64-bit constants.
'use strict';
const {createHash} = require('node:crypto');
const namespace = Buffer.from('11f47ad57b7342c0abae878b1e16adee','hex');
const args = [
    null, 'u1', 'i2', 'u2', 'i4', 'u4', 'i8', 'u8', 'f4', 'f8', 'c2', 'b1', 'string',
    'cinterface(IInspectable)', 'struct(Windows.Foundation.DateTime;i8)',
    'struct(Windows.Foundation.TimeSpan;i8)', 'g16', 'struct(Windows.Foundation.Point;f4;f4)',
    'struct(Windows.Foundation.Size;f4;f4)', 'struct(Windows.Foundation.Rect;f4;f4;f4;f4)'
];
function iid(ary, type) {
    if (!type || (!ary && type === 13)) return '{0, 0}';
    const piid = ary ? '61c17707' : '61c17706';
    const signature = 'pinterface({' + piid + '-2d65-11e0-9ae8-d48564015472};' + args[type] + ')';
    const uuid = createHash('sha1').update(namespace).update(signature, 'utf8').digest();
    uuid[6] = (uuid[6] & 15) | 0x50;
    uuid[8] = (uuid[8] & 63) | 0x80;
    const hex = offset => '0x' + uuid.readBigUInt64LE(offset).toString(16).padStart(16, '0') + 'ul';
    uuid.subarray(0, 4).reverse();
    uuid.subarray(4, 6).reverse();
    uuid.subarray(6, 8).reverse();
    return '{' + hex(0) + ', ' + hex(8) + '}';
}
for (let t = 0; t < args.length; ++t)
    process.stdout.write('    {' + iid(false, t) + ', ' + iid(true, t) + '},\n');
