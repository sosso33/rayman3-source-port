"""
Parse CodeWarrior (cfront-style) mangled C++ names into a small type tree and render C prototypes.

    fn_p_stCheatCodeProcedure__FP20HIE_tdstSuperObject_P18tdstNodeInterpret_
    -> Signature(name='fn_p_stCheatCodeProcedure', qual=None,
                 params=[ptr(class HIE_tdstSuperObject_), ptr(class tdstNodeInterpret_)])

cfront mangling does not encode the return type of an ordinary function (only of function
types and template functions), so Signature.ret is usually None.

Plain Python 3, no IDA dependency.
"""
import re

BUILTINS = {
    "v": "void", "c": "char", "s": "short", "i": "int", "l": "long", "x": "long long",
    "f": "float", "d": "double", "r": "long double", "b": "bool", "w": "wchar_t", "e": "...",
}
# operator names whose functions take no `this` even inside a class
STATIC_OPERATORS = {"__nw", "__dl", "__nwa", "__dla"}


class ParseError(Exception):
    pass


# ---- type tree ------------------------------------------------------------------------------
class Builtin:
    def __init__(self, name):
        self.name = name


class ClassName:
    """A (possibly qualified) class or namespace name: list of components."""
    def __init__(self, parts):
        self.parts = parts

    def __str__(self):
        return "::".join(self.parts)


class Ptr:
    def __init__(self, inner, ref=False):
        self.inner, self.ref = inner, ref


class Array:
    def __init__(self, size, inner):
        self.size, self.inner = size, inner


class Func:
    def __init__(self, params, ret):
        self.params, self.ret = params, ret


class MemberPtr:
    def __init__(self, cls, inner):
        self.cls, self.inner = cls, inner


class Qualified:
    """const/volatile wrapper."""
    def __init__(self, inner, const=False, volatile=False):
        self.inner, self.const, self.volatile = inner, const, volatile


class Signature:
    def __init__(self, name, qual, params, ret, const_method, static):
        self.name, self.qual, self.params, self.ret = name, qual, params, ret
        self.const_method, self.static = const_method, static


# ---- parser ---------------------------------------------------------------------------------
class _Parser:
    def __init__(self, s, i=0):
        self.s, self.i = s, i

    def peek(self, n=0):
        j = self.i + n
        return self.s[j] if j < len(self.s) else ""

    def take(self):
        c = self.peek()
        if not c:
            raise ParseError("unexpected end")
        self.i += 1
        return c

    def number(self):
        m = re.match(r"\d+", self.s[self.i:])
        if not m:
            raise ParseError("number expected at %d" % self.i)
        self.i += len(m.group())
        return int(m.group())

    def component(self):
        n = self.number()
        if self.i + n > len(self.s):
            raise ParseError("name runs past end")
        name = self.s[self.i:self.i + n]
        self.i += n
        return _pretty_template(name)

    def class_name(self):
        if self.peek() == "Q":
            self.take()
            if self.peek() == "_":          # Q_<count>_ for more than 9 components
                self.take()
                count = self.number()
                if self.take() != "_":
                    raise ParseError("bad Q_ count")
            else:
                count = int(self.take())
            return ClassName([self.component() for _ in range(count)])
        if self.peek().isdigit():
            return ClassName([self.component()])
        raise ParseError("class name expected")

    def type(self, params_so_far):
        const = volatile = False
        while self.peek() in ("C", "V"):
            if self.take() == "C":
                const = True
            else:
                volatile = True
        t = self._type_core(params_so_far)
        return Qualified(t, const, volatile) if (const or volatile) else t

    def _type_core(self, params_so_far):
        c = self.peek()
        if c == "P":
            self.take()
            return Ptr(self.type(params_so_far))
        if c == "R":
            self.take()
            return Ptr(self.type(params_so_far), ref=True)
        if c == "A":
            self.take()
            size = self.number()
            if self.take() != "_":
                raise ParseError("bad array")
            return Array(size, self.type(params_so_far))
        if c == "F":
            self.take()
            params = self.params(stop_at_underscore=True)
            if self.take() != "_":
                raise ParseError("function type without return type")
            return Func(params, self.type([]))
        if c == "M":
            self.take()
            cls = self.class_name()
            return MemberPtr(cls, self.type(params_so_far))
        if c == "U":
            self.take()
            b = self.take()
            if b not in "csilx":
                raise ParseError("bad unsigned")
            return Builtin("unsigned " + BUILTINS[b])
        if c == "S":
            self.take()
            if self.take() != "c":
                raise ParseError("bad signed")
            return Builtin("signed char")
        if c in BUILTINS:
            self.take()
            return Builtin(BUILTINS[c])
        if c == "Q" or c.isdigit():
            return self.class_name()
        raise ParseError("unknown type code %r at %d" % (c, self.i))

    def params(self, stop_at_underscore):
        out = []
        while self.peek() and not (stop_at_underscore and self.peek() == "_"):
            if self.peek() == "_":            # template function: return type follows
                break
            if self.peek() == "T":             # T<n>: repeat parameter n (1-based)
                self.take()
                n = int(self.take())
                out.append(out[n - 1])
                continue
            if self.peek() == "N":             # N<count><n>: repeat parameter n, count times
                self.take()
                count, n = int(self.take()), int(self.take())
                out.extend([out[n - 1]] * count)
                continue
            out.append(self.type(out))
        return out


def _pretty_template(name):
    """basic_string<c,Q23std14char_traits<c>> -> basic_string<char,std::char_traits<char>>."""
    lt = name.find("<")
    if lt < 0 or not name.endswith(">"):
        return name
    args, depth, start = [], 0, lt + 1
    for k in range(lt + 1, len(name) - 1):
        ch = name[k]
        if ch == "<":
            depth += 1
        elif ch == ">":
            depth -= 1
        elif ch == "," and depth == 0:
            args.append(name[start:k])
            start = k + 1
    args.append(name[start:len(name) - 1])
    pretty = []
    for a in args:
        try:
            p = _Parser(a)
            t = p.type([])
            pretty.append(render(t) if p.i == len(a) else a)
        except (ParseError, ValueError, IndexError):
            pretty.append(a)                  # literal value (e.g. an integer argument)
    return name[:lt] + "<" + ",".join(pretty) + ">"


def parse(mangled):
    """Return a Signature, or None if the name is not a mangled function name."""
    s = mangled[1:] if mangled.startswith(".") else mangled
    for k in [j for j in range(len(s) - 1) if s.startswith("__", j)]:
        if not s[:k].strip("_"):              # "__ct" etc.: the name itself starts with __
            continue
        try:
            p = _Parser(s, k + 2)
            qual = None
            if p.peek() == "Q" or p.peek().isdigit():
                qual = p.class_name()
            const_method = static = False
            if p.peek() == "C":
                p.take()
                const_method = True
            if p.peek() == "S":
                p.take()
                static = True
            if p.take() != "F":
                continue
            params = p.params(stop_at_underscore=False)
            ret = None
            if p.peek() == "_":
                p.take()
                ret = p.type([])
            if p.i != len(s):
                continue
            return Signature(_pretty_template(s[:k]), qual, params, ret, const_method, static)
        except (ParseError, ValueError, IndexError):
            continue
    return None


# ---- rendering ------------------------------------------------------------------------------
def render(t, decl="", type_name=str):
    """C declaration of type t around declarator decl. type_name maps a ClassName to a C name."""
    if isinstance(t, Builtin):
        return (t.name + " " + decl).strip()
    if isinstance(t, ClassName):
        return (type_name(t) + " " + decl).strip()
    if isinstance(t, Qualified):
        if isinstance(t.inner, (Builtin, ClassName)):
            q = ("const " if t.const else "") + ("volatile " if t.volatile else "")
            return q + render(t.inner, decl, type_name)
        q = (" const" if t.const else "") + (" volatile" if t.volatile else "")
        return render(t.inner, (q.strip() + " " + decl).strip(), type_name)
    if isinstance(t, Ptr):
        inner = t.inner.inner if isinstance(t.inner, Qualified) else t.inner
        d = "*" + decl
        if isinstance(inner, (Func, Array)):
            d = "(" + d + ")"
        return render(t.inner, d, type_name)
    if isinstance(t, Array):
        return render(t.inner, "%s[%d]" % (decl, t.size), type_name)
    if isinstance(t, Func):
        ps = ", ".join(render(p, "", type_name) for p in t.params) or "void"
        return render(t.ret, "%s(%s)" % (decl, ps), type_name)
    if isinstance(t, MemberPtr):
        return ("int " + decl).strip()        # member pointers: opaque
    raise TypeError(t)


def class_names(t, out):
    """Collect every ClassName used in t (to forward-declare them)."""
    if isinstance(t, ClassName):
        out.add(str(t))
    elif isinstance(t, (Ptr, Array, Qualified)):
        class_names(t.inner, out)
    elif isinstance(t, Func):
        for p in t.params:
            class_names(p, out)
        if t.ret:
            class_names(t.ret, out)
    elif isinstance(t, MemberPtr):
        class_names(t.inner, out)
    return out
