import re
TOK = re.compile(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()]+')

def parse(s):
    st = [[]]
    for t in TOK.findall(s):
        if t == '(':
            st.append([])
        elif t == ')':
            x = st.pop(); st[-1].append(x)
        else:
            st[-1].append(t)
    return st[0][0]

def f(n, k):
    return [c for c in n if isinstance(c, list) and c and c[0] == k]

def g(n, k):
    l = f(n, k); return l[0] if l else None
