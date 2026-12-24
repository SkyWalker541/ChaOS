#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# As an additional permission under section 7 of the GNU GPL version 3, you
# may load or link this file, and what it writes, with a game or other program
# under any license, and share the result, without that program having to be
# under the GPL. This file itself stays under the GPL.
"""ChaOS: the OpenGL ES 2 calls gl32 passes over, as C for both sides.

  gen.py OUTDIR      writes ops.h, client_gen.h and server_gen.h

One line a call: what it returns, its name, its arguments. An argument is a
letter and a name:
  i u f     a signed or unsigned word, a float
  <bytes    memory the call reads: the C expression after it is its size
  >bytes    memory the call writes, the same
A call with nothing coming back is queued and goes on; one with something is
waited for. Calls with state to keep or a size to work out are written by hand
in client.c and server.c, and only named here (HAND).
"""
import re, sys

CALLS = '''
v ActiveTexture u:texture
v AttachShader u:program u:shader
v BindAttribLocation u:program u:index <strlen(name)+1:name
v BindFramebuffer u:target u:framebuffer
v BindRenderbuffer u:target u:renderbuffer
v BindTexture u:target u:texture
v BlendColor f:red f:green f:blue f:alpha
v BlendEquation u:mode
v BlendEquationSeparate u:modeRGB u:modeAlpha
v BlendFunc u:sfactor u:dfactor
v BlendFuncSeparate u:srcRGB u:dstRGB u:srcAlpha u:dstAlpha
u CheckFramebufferStatus u:target
v Clear u:mask
v ClearColor f:red f:green f:blue f:alpha
v ClearDepthf f:depth
v ClearStencil i:s
v ColorMask b:red b:green b:blue b:alpha
v CompileShader u:shader
v CompressedTexImage2D u:target i:level u:internalformat i:width i:height i:border i:imageSize <imageSize:data
v CompressedTexSubImage2D u:target i:level i:xoffset i:yoffset i:width i:height u:format i:imageSize <imageSize:data
v CopyTexImage2D u:target i:level u:internalformat i:x i:y i:width i:height i:border
v CopyTexSubImage2D u:target i:level i:xoffset i:yoffset i:x i:y i:width i:height
u CreateProgram
u CreateShader u:type
v CullFace u:mode
v DeleteFramebuffers i:n <n*4:framebuffers
v DeleteProgram u:program
v DeleteRenderbuffers i:n <n*4:renderbuffers
v DeleteShader u:shader
v DeleteTextures i:n <n*4:textures
v DepthFunc u:func
v DepthMask b:flag
v DepthRangef f:n f:f
v DetachShader u:program u:shader
v Disable u:cap
v DiscardFramebufferEXT u:target i:n <n*4:attachments
v Enable u:cap
v Finish !
v FramebufferRenderbuffer u:target u:attachment u:renderbuffertarget u:renderbuffer
v FramebufferTexture2D u:target u:attachment u:textarget u:texture i:level
v FrontFace u:mode
v GenBuffers i:n >n*4:buffers
v GenFramebuffers i:n >n*4:framebuffers
v GenRenderbuffers i:n >n*4:renderbuffers
v GenTextures i:n >n*4:textures
v GenVertexArraysOES i:n >n*4:arrays
v GenerateMipmap u:target
i GetAttribLocation u:program <strlen(name)+1:name
i GetUniformLocation u:program <strlen(name)+1:name
v Hint u:target u:mode
b IsBuffer u:buffer
b IsEnabled u:cap
b IsFramebuffer u:framebuffer
b IsProgram u:program
b IsRenderbuffer u:renderbuffer
b IsShader u:shader
b IsTexture u:texture
b IsVertexArrayOES u:array
v LineWidth f:width
v LinkProgram u:program
v PolygonOffset f:factor f:units
v ReleaseShaderCompiler
v RenderbufferStorage u:target u:internalformat i:width i:height
v SampleCoverage f:value b:invert
v Scissor i:x i:y i:width i:height
v StencilFunc u:func i:ref u:mask
v StencilFuncSeparate u:face u:func i:ref u:mask
v StencilMask u:mask
v StencilMaskSeparate u:face u:mask
v StencilOp u:fail u:zfail u:zpass
v StencilOpSeparate u:face u:sfail u:dpfail u:dppass
v TexParameterf u:target u:pname f:param
v TexParameterfv u:target u:pname <4:params
v TexParameteri u:target u:pname i:param
v TexParameteriv u:target u:pname <4:params
v Uniform1f i:location f:v0
v Uniform1fv i:location i:count <count*4:value
v Uniform1i i:location i:v0
v Uniform1iv i:location i:count <count*4:value
v Uniform2f i:location f:v0 f:v1
v Uniform2fv i:location i:count <count*8:value
v Uniform2i i:location i:v0 i:v1
v Uniform2iv i:location i:count <count*8:value
v Uniform3f i:location f:v0 f:v1 f:v2
v Uniform3fv i:location i:count <count*12:value
v Uniform3i i:location i:v0 i:v1 i:v2
v Uniform3iv i:location i:count <count*12:value
v Uniform4f i:location f:v0 f:v1 f:v2 f:v3
v Uniform4fv i:location i:count <count*16:value
v Uniform4i i:location i:v0 i:v1 i:v2 i:v3
v Uniform4iv i:location i:count <count*16:value
v UniformMatrix2fv i:location i:count b:transpose <count*16:value
v UniformMatrix3fv i:location i:count b:transpose <count*36:value
v UniformMatrix4fv i:location i:count b:transpose <count*64:value
v UseProgram u:program
v ValidateProgram u:program
v VertexAttrib1f u:index f:x
v VertexAttrib1fv u:index <4:v
v VertexAttrib2f u:index f:x f:y
v VertexAttrib2fv u:index <8:v
v VertexAttrib3f u:index f:x f:y f:z
v VertexAttrib3fv u:index <12:v
v VertexAttrib4f u:index f:x f:y f:z f:w
v VertexAttrib4fv u:index <16:v
v Viewport i:x i:y i:width i:height
'''
# on both sides, by hand
HAND = '''BindBuffer BindVertexArrayOES DeleteVertexArraysOES BufferData BufferSubData DeleteBuffers DisableVertexAttribArray DrawArrays DrawElements
EnableVertexAttribArray Flush GetActiveAttrib GetActiveUniform GetAttachedShaders GetBooleanv
GetBufferParameteriv GetError GetFloatv GetFramebufferAttachmentParameteriv GetIntegerv GetProgramInfoLog
GetProgramiv GetRenderbufferParameteriv GetShaderInfoLog GetShaderPrecisionFormat GetShaderSource
GetShaderiv GetString GetTexParameterfv GetTexParameteriv GetUniformfv GetUniformiv GetVertexAttribPointerv
GetVertexAttribfv GetVertexAttribiv PixelStorei ReadPixels ShaderBinary ShaderSource TexImage2D
TexSubImage2D VertexAttribPointer'''.split()
# ops with no GL call of their own
MORE = 'PAD STAGE FETCH EGL SWAP GETV STREAM BYE'.split()

CT = {'i': 'GLint', 'u': 'GLuint', 'f': 'GLfloat', 'b': 'GLboolean', 'v': 'void'}


def parse():
    for l in CALLS.strip().split('\n'):
        w = l.split()
        args, sync = [], False
        for a in w[2:]:
            if a == '!':
                sync = True
                continue
            k, n = a.rsplit(':', 1)
            args.append((k[0], k[1:], n))
        yield w[0], w[1], args, sync


def main():
    out = sys.argv[1]
    ops, cl, sv, names = [], [], [], []
    for ret, name, args, sync in parse():
        ops.append(name)
        words = [a for a in args if a[0] not in '<>']
        inp = [a for a in args if a[0] == '<']
        outp = [a for a in args if a[0] == '>']
        assert len(inp) + len(outp) <= 1, name
        # the client's side
        sig = ', '.join('%s%s' % ({'<': 'const void *', '>': 'void *'}.get(k) or CT[k] + ' ', n) for k, e, n in args)
        c = ['GL_API %s gl%s(%s)' % (CT[ret], name, sig or 'void'), '{']
        size = '(uint32_t)(%s)' % inp[0][1] if inp else '0'
        if inp:
            c.append('\tuint32_t size = %s ? %s : 0;' % (inp[0][2], size))
            size = 'size'
        c.append('\tstruct chan *c = chan_get();')
        c.append('\tuint32_t *w_ = put(c, OP_%s, %d, %s, %s);' % (name, len(words), inp[0][2] if inp else 'NULL', size))
        c.append('')
        for i, (k, e, n) in enumerate(words):
            c.append('\tw_[%d] = %s;' % (i, 'fbits(%s)' % n if k == 'f' else '(uint32_t)' + n))
        if not words:
            c.append('\t(void)w_;')
        if ret == 'v' and not outp and not sync:
            c.append('\tsent(c);')
        else:
            c.append('\task(c, %s, %s);' % ((outp[0][2], '(uint32_t)(%s)' % outp[0][1]) if outp else ('NULL', '0')))
            if ret != 'v':
                c.append('\treturn (%s)c->s->ret;' % CT[ret])
        c += ['}', '']
        cl += c
        # the helper's
        call, i = [], 0
        for k, e, n in args:
            if k == '<':
                call.append('(const void *)p')
            elif k == '>':
                call.append('(void *)reply(c, (uint32_t)(%s))' % re.sub(r'\b(%s)\b' % '|'.join(x[2] for x in words), lambda m: 'w[%d]' % [x[2] for x in words].index(m[1]), e))
            else:
                call.append({'f': 'bitsf(w[%d])', 'b': '(GLboolean)w[%d]', 'i': '(GLint)w[%d]', 'u': 'w[%d]'}[k] % i)
                i += 1
        x = 'G.%s(%s)' % (name, ', '.join(call))
        sv.append('\tcase OP_%s: %s; %sbreak;' % (name, x if ret == 'v' else 'c->s->ret = (uint32_t)' + x,
                  '' if ret == 'v' and not outp and not sync else 'answer(c); '))
        t = {'<': 'const void *', '>': 'void *'}
        names.append((name, CT[ret], ', '.join(t.get(k) or CT[k] for k, e, n in args) or 'void'))
    ops += HAND + MORE
    head = '/* made by tools/gl32/gen.py */\n'
    with open(out + '/ops.h', 'w') as f:
        f.write(head + 'enum {\n' + ''.join('\tOP_%s,\n' % o for o in ops) + '\tOP_COUNT\n};\n')
        f.write('#define OP_NAMES { ' + ', '.join('"%s"' % o for o in ops) + ' }\n')
    with open(out + '/client_gen.h', 'w') as f:
        f.write(head + '\n'.join(cl))
        f.write('\n#define GL_NAMES(X) ' + ' '.join('X(gl%s)' % n for n in sorted([n[0] for n in names] + HAND)) + '\n')
    with open(out + '/server_gen.h', 'w') as f:
        f.write(head + '#define GL_SIMPLE(X) \\\n' + ' \\\n'.join('\tX(%s, %s, (%s))' % n for n in names) + '\n')
        f.write('#define GL_DISPATCH \\\n' + ' \\\n'.join(sv) + '\n')


main()
