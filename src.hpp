#pragma once
#include <queue>
#include <string>
#include <unordered_set>
#include <vector>
namespace Grammar {
class NFA;
NFA MakeStar(const char &character);
NFA MakePlus(const char &character);
NFA MakeQuestion(const char &character);
NFA Concatenate(const NFA &nfa1, const NFA &nfa2);
NFA Union(const const NFA &nfa1, const NFA &nfa2);
NFA MakeSimple(const char &character);

enum class TransitionType { Epsilon, a, b };
struct Transition {
  TransitionType type;
  int to;
  Transition(TransitionType t, int v) : type(t), to(v) {}
};
class NFA {
private:
  int start;
  std::unordered_set<int> ends;
  std::vector<std::vector<Transition>> transitions;

public:
  NFA() = default;
  ~NFA() = default;
  std::unordered_set<int> GetEpsilonClosure(std::unordered_set<int> states) const {
    std::unordered_set<int> closure;
    std::queue<int> q;
    for (int s : states) {
      if (closure.find(s) != closure.end()) continue;
      q.push(s); closure.insert(s);
    }
    while (!q.empty()) {
      int u = q.front(); q.pop();
      for (const auto &tr : transitions[u]) {
        if (tr.type == TransitionType::Epsilon && !closure.count(tr.to)) {
          closure.insert(tr.to);
          q.push(tr.to);
        }
      }
    }
    return closure;
  }
  std::unordered_set<int> Advance(std::unordered_set<int> current, char c) const {
    std::unordered_set<int> cur = GetEpsilonClosure(current);
    std::unordered_set<int> next_raw;
    TransitionType want = (c == 'a') ? TransitionType::a : TransitionType::b;
    for (int s : cur) {
      if (s < 0 || s >= (int)transitions.size()) continue;
      for (const auto &tr : transitions[s]) if (tr.type == want) next_raw.insert(tr.to);
    }
    if (next_raw.empty()) return {};
    return GetEpsilonClosure(next_raw);
  }
  bool IsAccepted(int state) const { return ends.find(state) != ends.end(); }
  int GetStart() const { return start; }

  friend NFA MakeStar(const char &character);
  friend NFA MakePlus(const char &character);
  friend NFA MakeQuestion(const char &character);
  friend NFA MakeSimple(const char &character);
  friend NFA Concatenate(const NFA &nfa1, const NFA &nfa2);
  friend NFA Union(const NFA &nfa1, const NFA &nfa2);
};
class RegexChecker {
private:
  NFA nfa;
public:
  bool Check(const std::string &str) const {
    std::unordered_set<int> cur; cur.insert(nfa.GetStart());
    cur = nfa.GetEpsilonClosure(cur);
    for (char ch : str) {
      if (ch != 'a' && ch != 'b') return false;
      cur = nfa.Advance(cur, ch);
      if (cur.empty()) return false;
    }
    for (int s : cur) if (nfa.IsAccepted(s)) return true;
    return false;
  }
  RegexChecker(const std::string &regex) {
    auto buildTerm = [](const std::string &t) {
      bool has = false; NFA res;
      for (size_t i = 0; i < t.size(); ++i) {
        char ch = t[i];
        if (ch != 'a' && ch != 'b') continue;
        char nxt = (i + 1 < t.size()) ? t[i+1] : '\0';
        NFA atom;
        if (nxt == '*') { atom = MakeStar(ch); ++i; }
        else if (nxt == '+') { atom = MakePlus(ch); ++i; }
        else if (nxt == '?') { atom = MakeQuestion(ch); ++i; }
        else { atom = MakeSimple(ch); }
        if (!has) { res = atom; has = true; }
        else { res = Concatenate(res, atom); }
      }
      if (!has) { NFA e; e.start=0; e.ends.insert(0); e.transitions.assign(1, {}); return e; }
      return res;
    };
    std::vector<NFA> parts; size_t last = 0;
    for (size_t i = 0; i <= regex.size(); ++i) {
      if (i == regex.size() || regex[i] == '|') {
        parts.push_back(buildTerm(regex.substr(last, i - last)));
        last = i + 1;
      }
    }
    if (parts.empty()) { nfa.start=0; nfa.ends.insert(0); nfa.transitions.assign(1, {}); }
    else {
      NFA cur = parts[0];
      for (size_t i = 1; i < parts.size(); ++i) cur = Union(cur, parts[i]);
      nfa = cur;
    }
  }
};

inline NFA MakeStar(const char &ch) {
  NFA n; n.start = 0; n.ends.insert(0); n.transitions.assign(1, {});
  n.transitions[0].push_back({ch=='a'?TransitionType::a:TransitionType::b, 0});
  return n;
}
inline NFA MakePlus(const char &ch) {
  NFA n; n.start = 0; n.ends.insert(1); n.transitions.assign(2, {});
  TransitionType t = (ch=='a')?TransitionType::a:TransitionType::b;
  n.transitions[0].push_back({t,1});
  n.transitions[1].push_back({t,1});
  return n;
}
inline NFA MakeQuestion(const char &ch) {
  NFA n; n.start = 0; n.ends.insert(1); n.transitions.assign(2, {});
  n.transitions[0].push_back({TransitionType::Epsilon,1});
  n.transitions[0].push_back({ch=='a'?TransitionType::a:TransitionType::b,1});
  return n;
}
inline NFA Concatenate(const NFA &a, const NFA &b) {
  NFA r; int sa=a.transitions.size(), sb=b.transitions.size();
  r.start = a.start; r.transitions.assign(sa+sb, {});
  for (int i=0;i<sa;++i) r.transitions[i]=a.transitions[i];
  int off=sa;
  for (int i=0;i<sb;++i) for (auto &tr: b.transitions[i]) r.transitions[i+off].push_back({tr.type, tr.to+off});
  for (int e : a.ends) r.transitions[e].push_back({TransitionType::Epsilon, b.start+off});
  for (int e : b.ends) r.ends.insert(e+off);
  return r;
}
inline NFA Union(const NFA &a, const NFA &b) {
  NFA r; int sa=a.transitions.size(), sb=b.transitions.size();
  r.start = 0; r.transitions.assign(1+sa+sb, {});
  int o1=1, o2=1+sa;
  r.transitions[0].push_back({TransitionType::Epsilon, a.start+o1});
  r.transitions[0].push_back({TransitionType::Epsilon, b.start+o2});
  for (int i=0;i<sa;++i) for (auto &tr: a.transitions[i]) r.transitions[i+o1].push_back({tr.type, tr.to+o1});
  for (int i=0;i<sb;++i) for (auto &tr: b.transitions[i]) r.transitions[i+o2].push_back({tr.type, tr.to+o2});
  for (int e: a.ends) r.ends.insert(e+o1);
  for (int e: b.ends) r.ends.insert(e+o2);
  return r;
}
inline NFA MakeSimple(const char &ch) {
  NFA n; n.start = 0; n.ends.insert(1); n.transitions.assign(2, {});
  n.transitions[0].push_back({ch=='a'?TransitionType::a:TransitionType::b,1});
  return n;
}
} // namespace Grammar
