import re
def add(path, names, section):
    s = open(path, encoding='utf-8').read()
    for n in names:
        pat = re.compile(r'(?m)^((?:static\s+)?(?:inline\s+)?)((?:[A-Za-z_][A-Za-z0-9_:<>*&\s]*?)\s+)' + re.escape(n) + r'\(')
        m = pat.search(s)
        if not m:
            print('MISS', path, n)
            continue
        pre = m.group(1)
        attr = '__attribute__((section("' + section + '"), noinline)) '
        rep = pre + attr + m.group(2) + n + '('
        s = s[:m.start()] + rep + s[m.end():]
        print('OK', path, n)
    open(path, 'w', encoding='utf-8').write(s)

add('source/gfx.cpp', ['Graphics::fillRect', 'Graphics::drawRegion', 'Graphics::fillArc', 'Graphics::drawRGB', 'Graphics::drawSubstring', 'fillPolyMain'], '.itcm.text.gfx')
add('source/core.cpp', ['Matrix::setRotation', 'Matrix::multMatrices', 'Matrix::mulVector', 'Matrix::mulDirection', 'Matrix::mul', 'Matrix::invert'], '.itcm.text.core')
add('source/bounce.cpp', ['BounceObject::draw', 'BounceObject::updatePhysics', 'BounceObject::checkCollisions', 'BounceObject::fillStretchedCircle'], '.itcm.text.bounce')
add('source/objects.cpp', ['SpriteObject::draw', 'GeometryObject::draw', 'EnemyObject::updatePhysics', 'WaterObject::draw'], '.itcm.text.objects')
add('source/gameobj.cpp', ['GameObject::drawSceneTree'], '.itcm.text.gameobj')
add('source/runtime.cpp', ['GameRuntime::drawImageRes', 'GameRuntime::drawAnimatedImageRes', 'GameRuntime::drawImageResAnchored'], '.itcm.text.runtime')
