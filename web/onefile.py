# web/puda.html: the page in one file, to open from the disk: there Chrome lets it send the samples to the FM-1
import re
one = lambda p: re.sub(r'^export (?=(async )?(function|const|class))', '', re.sub(r'^import .*$', '', open(p).read(), flags=re.M), flags=re.M)
h, a = open('web/index.html').read(), '<script src="puda.js"></script>'
assert h.count(a) == 1
fm1 = 'const FM1 = (() => {\n' + one('base/web/fm1ports.js') + one('base/web/companion/companion.js') + '\nreturn { Companion, pairs, usualName };\n})();\n'
open('web/puda.html', 'w').write(h.replace(a, '<script id="core">' + open('web/puda.js').read() + '</script>\n<script>' + fm1 + '</script>'))
