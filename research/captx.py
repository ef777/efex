# Reversible capital transform for research: an upper-case letter becomes ESC1 + lower case; a word of 2+ upper-case
# letters becomes ESC2 + lower-case word. Bytes 1 and 2 in the input are escaped with byte 3. UTF-8 Turkish letters included.
import sys
UP = {'Ç':'ç','Ğ':'ğ','İ':'i','Ö':'ö','Ş':'ş','Ü':'ü','I':'ı'}
def low(c, tr):
    if c in UP and (c != 'I' or tr): return UP[c]
    return c.lower()
def isup(c): return c.isupper() and len(low(c, True)) == 1
def fwd(s, tr):
    o = []; i = 0; n = len(s)
    while i < n:
        c = s[i]
        if c in '\x01\x02\x03': o.append('\x03' + c); i += 1; continue
        if isup(c):
            j = i
            while j < n and isup(s[j]): j += 1
            if j - i >= 2: o.append('\x02' + ''.join(low(x, tr) for x in s[i:j])); i = j; continue
            o.append('\x01' + low(c, tr)); i += 1; continue
        o.append(c); i += 1
    return ''.join(o)
if __name__ == '__main__':
    tr = sys.argv[3] == 'tr' if len(sys.argv) > 3 else False
    s = open(sys.argv[1], encoding='utf-8', errors='surrogateescape').read()
    open(sys.argv[2], 'w', encoding='utf-8', errors='surrogateescape', newline='').write(fwd(s, tr))
