#!/usr/bin/env python3
"""The body of sim/tools/dev/precheck.sh; see that file's header for what it is and what it covers.

precheck.py <worktree> <base-ref> [file...]

For each file, its flags come from, in order of preference:
  1. a compile_commands.json that lists the file by its absolute path ($PRECHECK_COMPDB, a ':'-list of
     paths or 'none'; by default every <worktree>/build*/compile_commands.json, newest first): its -I,
     -isystem, -iquote, -D, -U, -include and -std, exactly as that tree compiles the file;
  2. the CMake files read here: the target(s) that list the file, their target_include_directories and
     target_compile_definitions with every PUBLIC/INTERFACE requirement of what they link, and the
     file's own set_source_files_properties / set_property(SOURCE) properties;
  3. a file named on the command line that no target lists: every module's include/ and every
     path-valued definition in the tree.
A file found by none of them, in diff mode, is NOT COVERED (no CMake target builds it).
The warnings are always the project's set (sim/CMakeLists.txt, netlab_warnings) plus the file's
COMPILE_OPTIONS from the CMake files with each compiler-id generator expression resolved for the
compiler running; a file compiled with NETLAB_REFPORT_VERBATIM_C_RELAXATION is checked for errors only.
"""
import concurrent.futures
import json
import os
import pathlib
import re
import shlex
import shutil
import subprocess
import sys
import tempfile

WARN = ['-Wall', '-Wextra', '-Wpedantic', '-Wshadow', '-Wconversion', '-Werror']
UNRES = '\x00'
RELAX = 'NETLAB_REFPORT_VERBATIM_C_RELAXATION'


# ---------------------------------------------------------------- CMake reading
def cmake_commands(text):
    """(name, [(value, quoted)]) for every command invocation, comments removed."""
    out, i, n = [], 0, len(text)
    ident = re.compile(r'[A-Za-z_][A-Za-z0-9_]*[ \t]*\(')
    while i < n:
        c = text[i]
        if c == '#':
            m = re.match(r'#\[(=*)\[', text[i:i + 40])
            if m:
                end = text.find(']' + m.group(1) + ']', i)
                i = n if end < 0 else end + len(m.group(1)) + 2
            else:
                j = text.find('\n', i)
                i = n if j < 0 else j
            continue
        if c.isalpha() or c == '_':
            m = ident.match(text, i)
            if m and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == '_')):
                name = m.group(0).rstrip(' \t(').lower()
                args, i = _args(text, m.end())
                out.append((name, args))
                continue
            while i < n and (text[i].isalnum() or text[i] == '_'):
                i += 1
            continue
        i += 1
    return out


def _quoted(text, i):
    """text[i] is '"'; returns (content, index after the closing quote)."""
    i += 1
    buf = []
    while i < len(text) and text[i] != '"':
        if text[i] == '\\' and i + 1 < len(text):
            nx = text[i + 1]
            buf.append({'n': '\n', 't': '\t', ';': '\\;'}.get(nx, nx) if nx != '\n' else '')
            i += 2
            continue
        buf.append(text[i])
        i += 1
    return ''.join(buf), i + 1


def _args(text, i):
    args, depth, n = [], 1, len(text)
    while i < n:
        c = text[i]
        if c in ' \t\r\n':
            i += 1
        elif c == '#':
            j = text.find('\n', i)
            i = n if j < 0 else j
        elif c == '(':
            depth += 1
            i += 1
        elif c == ')':
            depth -= 1
            i += 1
            if depth == 0:
                return args, i
        elif c == '"':
            v, i = _quoted(text, i)
            args.append((v, True))
        else:
            buf = []
            while i < n and text[i] not in ' \t\r\n()#':
                if text[i] == '"':
                    v, i = _quoted(text, i)
                    buf.append('"' + v + '"')
                elif text[i] == '\\' and i + 1 < n:
                    buf.append(text[i:i + 2])
                    i += 2
                else:
                    buf.append(text[i])
                    i += 1
            args.append((''.join(buf), False))
    return args, i


def expand(s, env):
    pat = re.compile(r'\$\{([A-Za-z0-9_.+-]*)\}')
    for _ in range(20):
        new = pat.sub(lambda m: env.get(m.group(1), UNRES), s)
        new = re.sub(r'\$ENV\{[^}]*\}', UNRES, new)
        if new == s:
            break
        s = new
    return s


def split_list(s):
    """A CMake list: split on ';' outside generator expressions."""
    out, depth, cur, i = [], 0, [], 0
    while i < len(s):
        if s.startswith('$<', i):
            depth += 1
            cur.append('$<')
            i += 2
            continue
        c = s[i]
        if c == '>' and depth:
            depth -= 1
        if c == '\\' and s[i + 1:i + 2] == ';':
            cur.append(';')
            i += 2
            continue
        if c == ';' and depth == 0:
            out.append(''.join(cur))
            cur = []
        else:
            cur.append(c)
        i += 1
    out.append(''.join(cur))
    return [x for x in out if x != '']


def items(args, env):
    out = []
    for v, quoted in args:
        e = expand(v, env)
        out.extend([e] if quoted else split_list(e))
    return out


def genex(item, family):
    """Resolve the generator expressions this project uses; None drops the item."""
    m = re.fullmatch(r'\$<\$<(?:C|CXX)_COMPILER_ID:(\w+)>:(.*)>', item)
    if m:
        return m.group(2) if m.group(1) == family else None
    m = re.fullmatch(r'\$<BUILD_INTERFACE:(.*)>', item)
    if m:
        return m.group(1)
    if '$<' in item:
        return None
    return item


class Tree:
    SCOPES = {'PUBLIC', 'PRIVATE', 'INTERFACE'}

    def __init__(self, sim):
        self.sim = sim
        self.targets = {}           # name -> dict(srcs=set, inc={scope: []}, defs={scope: []}, links={scope: []})
        self.alias = {}
        self.src_targets = {}       # abs source -> [target]
        self.src_props = {}         # abs source -> dict(defs=[], opts=[], inc=[])
        self.path_defs = set()      # NAME of every path-valued definition (the fallback)
        self.c_std = {}             # source dir -> C standard
        top_env = self._env(sim, sim / 'CMakeLists.txt')
        self._run(sim / 'CMakeLists.txt', sim, top_env, top=True)
        for cm in sorted(sim.rglob('CMakeLists.txt')):
            if cm.parent == sim or any(p.startswith('build') for p in cm.relative_to(sim).parts):
                continue
            env = dict(top_env)
            env.update(self._env(cm.parent, cm))
            self._run(cm, cm.parent, env)

    def _env(self, srcdir, listfile):
        return {'CMAKE_CURRENT_SOURCE_DIR': str(srcdir), 'CMAKE_SOURCE_DIR': str(self.sim),
                'PROJECT_SOURCE_DIR': str(self.sim), 'CMAKE_CURRENT_LIST_DIR': str(listfile.parent),
                'netlab_SOURCE_DIR': str(self.sim)}

    def target(self, name):
        name = self.alias.get(name, name)
        return self.targets.setdefault(name, {'inc': {}, 'defs': {}, 'links': {}, 'opts': {}})

    def _scoped(self, name, its, key):
        t = self.target(name)
        scope = 'PRIVATE'
        for x in its:
            if x in self.SCOPES:
                scope = x
            elif x in ('SYSTEM', 'BEFORE', 'AFTER'):
                continue
            else:
                t[key].setdefault(scope, []).append(x)

    def _abs(self, p, srcdir):
        if UNRES in p or p.startswith('$<'):
            return None
        q = pathlib.Path(p)
        return str((q if q.is_absolute() else srcdir / q).resolve())

    def _add_src(self, tname, srcs, srcdir):
        for s in srcs:
            a = self._abs(s, srcdir)
            if a and a.endswith(('.c', '.cpp', '.cc', '.cxx')):
                self.src_targets.setdefault(a, []).append(self.alias.get(tname, tname))

    def _props(self, files, kv, srcdir, append=True):
        for f in files:
            a = self._abs(f, srcdir)
            if not a:
                continue
            pr = self.src_props.setdefault(a, {'defs': [], 'opts': [], 'inc': [], 'relax': False})
            for k, vals in kv:
                if k == 'COMPILE_DEFINITIONS':
                    pr['defs'] += vals
                elif k == 'COMPILE_OPTIONS':
                    pr['opts'] += vals
                elif k == 'INCLUDE_DIRECTORIES':
                    pr['inc'] += [self._abs(v, srcdir) or UNRES for v in vals]

    def _run(self, listfile, srcdir, env, top=False):
        try:
            text = listfile.read_text(errors='replace')
        except OSError:
            return
        skip = 0
        for name, args in cmake_commands(text):
            if name in ('function', 'macro', 'foreach', 'while'):
                skip += 1
                continue
            if name in ('endfunction', 'endmacro', 'endforeach', 'endwhile'):
                skip = max(0, skip - 1)
                continue
            if skip:
                continue
            raw = ' '.join(v for v, _ in args)
            its = items(args, env)
            for v, _ in args:
                for m in re.finditer(r'\b([A-Z][A-Z0-9_]+)=\\?"?\$\{', v):
                    self.path_defs.add(m.group(1))
            if not its:
                continue
            if name == 'set':
                vals = its[1:]
                for kw in ('CACHE', 'PARENT_SCOPE'):
                    if kw in vals:
                        vals = vals[:vals.index(kw)]
                env[its[0]] = ';'.join(vals)
                if its[0] == 'CMAKE_C_STANDARD' and vals:
                    self.c_std[str(srcdir)] = vals[0]
            elif name == 'list' and its[0] in ('APPEND', 'PREPEND') and len(its) > 1:
                cur = split_list(env.get(its[1], ''))
                env[its[1]] = ';'.join(cur + its[2:] if its[0] == 'APPEND' else its[2:] + cur)
            elif name == 'include' and its[0].endswith('.cmake'):
                p = pathlib.Path(its[0])
                p = p if p.is_absolute() else srcdir / p
                if p.is_file():
                    sub = dict(env)
                    sub['CMAKE_CURRENT_LIST_DIR'] = str(p.parent)
                    self._run(p, srcdir, sub)
                    env.update({k: v for k, v in sub.items() if k != 'CMAKE_CURRENT_LIST_DIR'})
            elif name in ('add_executable', 'add_library'):
                tname, rest = its[0], its[1:]
                if 'ALIAS' in rest and len(rest) > rest.index('ALIAS') + 1:
                    self.alias[tname] = rest[rest.index('ALIAS') + 1]
                    continue
                if 'IMPORTED' in rest:
                    continue
                self.target(tname)
                self._add_src(tname, [x for x in rest if x not in (
                    'STATIC', 'SHARED', 'OBJECT', 'INTERFACE', 'MODULE', 'EXCLUDE_FROM_ALL', 'WIN32')], srcdir)
            elif name == 'target_sources':
                self._add_src(its[0], [x for x in its[1:] if x not in self.SCOPES], srcdir)
            elif name == 'target_include_directories':
                self._scoped(its[0], [x if x in self.SCOPES or x in ('SYSTEM', 'BEFORE', 'AFTER')
                                      else (self._abs(x, srcdir) or UNRES) for x in its[1:]], 'inc')
            elif name == 'target_compile_definitions':
                self._scoped(its[0], its[1:], 'defs')
            elif name == 'target_compile_options':
                self._scoped(its[0], its[1:], 'opts')
            elif name == 'target_link_libraries':
                self._scoped(its[0], [x for x in its[1:] if x not in ('debug', 'optimized', 'general')], 'links')
            elif name == 'set_source_files_properties' and 'PROPERTIES' in its:
                k = its.index('PROPERTIES')
                files = [f for f in its[:k]]
                if 'TARGET_DIRECTORY' in files:
                    files = files[:files.index('TARGET_DIRECTORY')]
                if 'DIRECTORY' in files:
                    files = files[:files.index('DIRECTORY')]
                # the property values: a quoted value is one CMake list
                pv = []
                vals = args[[i for i, (v, _) in enumerate(args) if v == 'PROPERTIES'][0] + 1:]
                for j in range(0, len(vals) - 1, 2):
                    pv.append((vals[j][0], split_list(expand(vals[j + 1][0], env))))
                self._props(files, pv, srcdir)
                if RELAX in raw:
                    for f in files:
                        a = self._abs(f, srcdir)
                        if a:
                            self.src_props[a]['relax'] = True
            elif name == 'set_property' and its[0] == 'SOURCE' and 'PROPERTY' in its:
                k = its.index('PROPERTY')
                files = its[1:k]
                for kw in ('TARGET_DIRECTORY', 'DIRECTORY', 'APPEND', 'APPEND_STRING'):
                    if kw in files:
                        files = files[:files.index(kw)]
                self._props(files, [(its[k + 1], its[k + 2:])], srcdir)
                if RELAX in raw:
                    for f in files:
                        a = self._abs(f, srcdir)
                        if a:
                            self.src_props[a]['relax'] = True

    def usage(self, tname, key, seen=None, own=True):
        """A target's requirement `key`: its own (every scope) or, for a dependency, PUBLIC+INTERFACE,
        and those of everything it links publicly."""
        seen = set() if seen is None else seen
        tname = self.alias.get(tname, tname)
        if tname in seen or tname not in self.targets:
            return []
        seen.add(tname)
        t = self.targets[tname]
        scopes = ('PRIVATE', 'PUBLIC', 'INTERFACE') if own else ('PUBLIC', 'INTERFACE')
        out = [x for s in scopes for x in t[key].get(s, [])]
        for s in scopes:
            for dep in t['links'].get(s, []):
                out += self.usage(dep, key, seen, own=False)
        return out


# ---------------------------------------------------------------- compile_commands.json
def compdb_entries(worktree):
    spec = os.environ.get('PRECHECK_COMPDB')
    if spec == 'none':
        return {}, []
    paths = [pathlib.Path(p) for p in spec.split(':')] if spec else sorted(
        worktree.glob('build*/compile_commands.json'), key=lambda p: p.stat().st_mtime, reverse=True)
    found, used = {}, []
    for p in paths:
        try:
            data = json.loads(p.read_text())
        except (OSError, ValueError):
            continue
        used.append(str(p))
        for e in data:
            f = pathlib.Path(e['file'])
            f = str((f if f.is_absolute() else pathlib.Path(e['directory']) / f).resolve())
            if f not in found:
                found[f] = (e, str(p))
    return found, used


def compdb_flags(entry):
    argv = entry.get('arguments') or shlex.split(entry['command'])
    out, i, d = [], 1, pathlib.Path(entry['directory'])
    while i < len(argv):
        a = argv[i]
        for opt in ('-I', '-isystem', '-iquote', '-include', '-D', '-U'):
            if a == opt and i + 1 < len(argv):
                v = argv[i + 1]
                if opt in ('-I', '-isystem', '-iquote', '-include') and not os.path.isabs(v):
                    v = str(d / v)
                out += [opt, v]
                i += 1
                break
            if a.startswith(opt) and len(a) > len(opt) and opt in ('-I', '-D', '-U'):
                v = a[len(opt):]
                if opt == '-I' and not os.path.isabs(v):
                    v = str(d / v)
                out.append(opt + v)
                break
        else:
            if a.startswith('-std='):
                out.append(a)
        i += 1
    return out


# ---------------------------------------------------------------- the check
def main(argv):
    if len(argv) < 3:
        print('usage: precheck.sh <worktree> <base-ref> [file...]', file=sys.stderr)
        return 2
    w = pathlib.Path(argv[1]).resolve()
    base, explicit = argv[2], argv[3:]
    sim = w / 'sim'
    mods = sim / 'modules'
    if not mods.is_dir():
        print(f'precheck: {w} has no sim/modules', file=sys.stderr)
        return 2

    def compilers(var, default):
        return (os.environ.get(var) or default).split()
    cxxs, ccs = compilers('CXX', 'g++ clang++-21'), compilers('CC', 'gcc clang-21')
    if not any(shutil.which(c) for c in cxxs + ccs):
        print(f'precheck: none of {" ".join(cxxs + ccs)} is on PATH', file=sys.stderr)
        return 2
    family = {}
    for c in cxxs + ccs:
        if shutil.which(c):
            v = subprocess.run([c, '--version'], capture_output=True, text=True).stdout
            family[c] = 'Clang' if 'clang' in v.lower() else 'GNU'

    if explicit:
        files = []
        for f in explicit:
            p = pathlib.Path(f)
            p = (p if p.is_absolute() else w / p).resolve()
            files.append(str(p.relative_to(w)) if p.is_relative_to(w) else str(p))
    else:
        if subprocess.run(['git', '-C', str(w), 'rev-parse', '--verify', '-q', base + '^{commit}'],
                          capture_output=True).returncode:
            print(f'precheck: unknown base-ref {base}', file=sys.stderr)
            return 2
        files = subprocess.run(['git', '-C', str(w), 'diff', '--name-only', '--diff-filter=AM', base, '--',
                                'sim/*.c', 'sim/*.cpp', ':(exclude)sim/tools/dev/precheck-fixtures'],
                               capture_output=True, text=True).stdout.split()

    tree = Tree(sim)
    cdb, cdb_used = compdb_entries(w)

    deps = pathlib.Path(os.environ.get('HOME', '/')) / '.cache' / 'netlab-deps'
    tmp = tempfile.mkdtemp(prefix='precheck.', dir=os.environ.get('TMPDIR'))
    notes, dep_inc = [], []
    catch_src = pathlib.Path(os.environ.get('FETCHCONTENT_SOURCE_DIR_CATCH2') or deps / 'catch2-src')
    if (catch_src / 'src/catch2/catch_test_macros.hpp').is_file():
        (pathlib.Path(tmp) / 'catch2').mkdir()
        (pathlib.Path(tmp) / 'catch2/catch_user_config.hpp').write_text('')
        dep_inc += ['-isystem', tmp, '-isystem', str(catch_src / 'src')]
        notes.append(f"Catch2 from {catch_src}, its user config stubbed with Catch2's defaults")
    elif pathlib.Path('/usr/include/catch2/catch_test_macros.hpp').is_file():
        notes.append('Catch2 from /usr/include')
    elif pathlib.Path('/usr/local/include/catch2/catch_test_macros.hpp').is_file():
        dep_inc += ['-isystem', '/usr/local/include']
        notes.append('Catch2 from /usr/local/include')
    else:
        notes.append('Catch2 not found: a file that includes it fails with a missing header')
    for var, sub in (('FETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON', 'nlohmann_json-src'),
                     ('FETCHCONTENT_SOURCE_DIR_FLATBUFFERS', 'flatbuffers-src')):
        d = pathlib.Path(os.environ.get(var) or deps / sub) / 'include'
        if d.is_dir():
            dep_inc += ['-isystem', str(d)]
    notes.append('compile_commands.json: ' + (', '.join(cdb_used) if cdb_used else 'none'))

    def defs_flags(defs):
        out, seen = [], set()
        for d in defs:
            if UNRES in d:
                name = d.split('=', 1)[0]
                d = f'{name}="x"' if '=' in d and d.split('=', 1)[1].startswith('"') else name + '=1'
            name = d.split('=', 1)[0]
            if name not in seen:
                seen.add(name)
                out.append('-D' + d)
        return out

    def plan(rel):
        """(source, flags_by_family, relaxed, unresolved_includes) or None for no target."""
        a = str((w / rel).resolve())
        is_c = rel.endswith('.c')
        pr = tree.src_props.get(a, {'defs': [], 'opts': [], 'inc': [], 'relax': False})
        relaxed = pr['relax'] or '/ref/src/' in rel
        tnames = tree.src_targets.get(a, [])
        mod_dir = None
        for p in pathlib.Path(a).parents:
            if p.parent == mods:
                mod_dir = str(p)
        # C: the module's CMAKE_C_STANDARD with CMake's default extensions, or the compiler's default
        # when the module sets none, as CMake does; C++: CMAKE_CXX_STANDARD 23 (sim/CMakeLists.txt).
        cs = tree.c_std.get(mod_dir or '')
        std = ('-std=gnu' + cs if cs else None) if is_c else '-std=c++23'
        common = ['-I' + str(pathlib.Path(a).parent)]
        unresolved = False
        if a in cdb:
            entry, src = cdb[a]
            fl = compdb_flags(entry)
            if std and not any(x.startswith('-std=') for x in fl):
                fl.append(std)
            source = 'compile_commands ' + src
            # the dependency directories last, so they are reached only when the tree's own are gone
            base_flags = common + fl + dep_inc
        elif tnames:
            t = tnames[0]
            inc = pr['inc'] + tree.usage(t, 'inc')
            unresolved = any(UNRES in x for x in inc)
            inc = [x for x in dict.fromkeys(inc) if UNRES not in x]
            defs = [x for x in pr['defs'] + tree.usage(t, 'defs') if not x.startswith('$<')]
            source = 'cmake target ' + t
            base_flags = common + ([std] if std else []) + ['-I' + x for x in inc] + defs_flags(defs) + dep_inc
        elif explicit:
            inc = [str(d) for d in sorted(mods.glob('*/include'))] + [str(mods / 'refport/ref/include')]
            defs = ['HOST_PC_INTEL_LINUX', 'OPD_PARALLEL', 'OPD_DES', 'VOSD_NO_FIN='] + \
                   [f'{n}="x"' for n in sorted(tree.path_defs)]
            source = 'no target: every module include/'
            base_flags = common + ([std] if std else []) + ['-I' + x for x in inc] + defs_flags(defs) + dep_inc
        else:
            return None
        by_family = {}
        for fam in ('GNU', 'Clang'):
            opts = []
            for t in tnames[:1]:
                opts += [genex(x, fam) for x in tree.usage(t, 'opts')]
            opts += [genex(x, fam) for x in pr['opts']]
            opts = [x for x in opts if x and (x.startswith(('-W', '-U', '-D')) and UNRES not in x)]
            warn = ['-w'] if relaxed else WARN + opts
            by_family[fam] = base_flags + warn
        return source, by_family, relaxed, unresolved

    jobs = []
    out_lines = {}
    fails = nc = 0
    for rel in files:
        if not (w / rel).is_file():
            out_lines[rel] = [f'FAIL {rel}: no such file']
            fails += 1
            continue
        p = plan(rel)
        if p is None:
            out_lines[rel] = [f'NOT COVERED (no CMake target builds it): {rel}']
            nc += 1
            continue
        comps = ccs if rel.endswith('.c') else cxxs
        out_lines[rel] = []
        for c in comps:
            jobs.append((rel, c, p))

    def run(job):
        rel, c, (source, by_family, relaxed, unresolved) = job
        if c not in family:
            return job, 'nc', f'NOT COVERED (no {c} on PATH): {rel}', ''
        r = subprocess.run([c, '-fsyntax-only'] + by_family[family[c]] + [str(w / rel)],
                           capture_output=True, text=True, cwd=str(w))
        mode = ' (relaxed C: errors only)' if relaxed else ''
        if r.returncode == 0:
            return job, 'ok', f'ok   {rel} [{c}]{mode} ({source})', ''
        err = r.stderr
        m = re.search(r"fatal error: (?:([^:\n]+): No such file|'([^']+)' file not found)", err)
        missing = (m.group(1) or m.group(2)) if m else None
        if re.search(r'fatal error: .*(_generated\.h|\.fbs)', err):
            return job, 'nc', f'NOT COVERED (generated header): {rel} [{c}]', ''
        if missing and unresolved:
            return job, 'nc', f'NOT COVERED (header {missing} from a build-tree directory): {rel} [{c}]', ''
        if missing and any(True for _ in sim.glob('**/' + missing)
                           if not any(q.startswith('build') for q in _.relative_to(sim).parts)):
            return job, 'nc', (f'NOT COVERED (include path: {missing} is in sim/ but not on the paths '
                               f'read for this file, {source}): {rel} [{c}]'), ''
        detail = '\n'.join([l for l in err.splitlines() if 'error' in l or 'warning' in l][:6])
        return job, 'fail', f'FAIL {rel} [{c}]{mode} ({source})', detail

    njobs = int(os.environ.get('PRECHECK_JOBS', '4'))
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, njobs)) as ex:
        for job, kind, line, detail in ex.map(run, jobs):
            out_lines[job[0]].append(line + ('\n' + detail if detail else ''))
            if kind == 'fail':
                fails += 1
            elif kind == 'nc':
                nc += 1
    shutil.rmtree(tmp, ignore_errors=True)
    for rel in files:
        for line in out_lines.get(rel, []):
            print(line)
    print(f'precheck: {len(files)} files, {fails} failures, {nc} not covered ({"; ".join(notes)}; '
          f'headers via their includers; relaxed C files errors-only)')
    return 3 if fails else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
