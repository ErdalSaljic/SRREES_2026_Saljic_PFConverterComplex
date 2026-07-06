#include "MatpowerCase.h"

#include <fo/FileOperations.h>
#include <mu/ScopedCLocale.h>

#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace mp
{

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kInf = 1.0e100; // MATPOWER 'Inf' surrogate (matches the Python port)

inline bool isAlphaCh(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
inline bool isAlnumCh(char c) { return isAlphaCh(c) || (c >= '0' && c <= '9'); }

// ----------------------------------------------------------------------------
// Recursive-descent evaluator for MATPOWER scalar expressions (no eval()).
// Grammar (standard precedence, '^' right-associative):
//   expr    := term  (('+' | '-') term)*
//   term    := unary (('*' | '/') unary)*
//   unary   := ('+' | '-') unary | power
//   power   := primary ('^' unary)?
//   primary := number | name '(' args ')' | name | '(' expr ')'
// ----------------------------------------------------------------------------
class ExprParser
{
public:
    explicit ExprParser(const char* p) : _p(p) {}

    double parse()
    {
        skipWs();
        if (*_p == 0)            // empty / blank expression
            return 0.0;
        return parseExpr();
    }

private:
    const char* _p;

    void skipWs() { while (*_p == ' ' || *_p == '\t') ++_p; }

    double parseExpr()
    {
        double v = parseTerm();
        for (;;)
        {
            skipWs();
            char c = *_p;
            if (c == '+')      { ++_p; v += parseTerm(); }
            else if (c == '-') { ++_p; v -= parseTerm(); }
            else break;
        }
        return v;
    }

    double parseTerm()
    {
        double v = parseUnary();
        for (;;)
        {
            skipWs();
            char c = *_p;
            if (c == '*')      { ++_p; v *= parseUnary(); }
            else if (c == '/') { ++_p; v /= parseUnary(); }
            else break;
        }
        return v;
    }

    double parseUnary()
    {
        skipWs();
        char c = *_p;
        if (c == '+') { ++_p; return parseUnary(); }
        if (c == '-') { ++_p; return -parseUnary(); }
        return parsePower();
    }

    double parsePower()
    {
        double base = parsePrimary();
        skipWs();
        if (*_p == '^')
        {
            ++_p;
            double e = parseUnary(); // right-assoc; allows e.g. 2^-3
            return std::pow(base, e);
        }
        return base;
    }

    double parsePrimary()
    {
        skipWs();
        char c = *_p;

        if (c == '(')
        {
            ++_p;
            double v = parseExpr();
            skipWs();
            if (*_p == ')') ++_p;
            return v;
        }

        if ((c >= '0' && c <= '9') || c == '.')
        {
            char* end = nullptr;
            double v = std::strtod(_p, &end);
            if (end == _p) { ++_p; return 0.0; } // shouldn't happen; stay safe
            _p = end;
            return v;
        }

        if (isAlphaCh(c))
        {
            const char* start = _p;
            while (isAlnumCh(*_p)) ++_p;
            std::string name(start, static_cast<size_t>(_p - start));

            skipWs();
            if (*_p == '(')
            {
                ++_p;
                std::vector<double> args;
                skipWs();
                if (*_p != ')')
                {
                    args.push_back(parseExpr());
                    skipWs();
                    while (*_p == ',')
                    {
                        ++_p;
                        args.push_back(parseExpr());
                        skipWs();
                    }
                }
                if (*_p == ')') ++_p;
                return applyFunc(name, args);
            }
            return applyConst(name);
        }

        // Unrecognized character: consume it to avoid an infinite loop.
        if (c != 0) ++_p;
        return 0.0;
    }

    static double applyConst(const std::string& name)
    {
        if (name == "pi") return kPi;
        if (name == "Inf" || name == "inf" || name == "Infinity") return kInf;
        if (name == "e") return 2.71828182845904523536;
        return 0.0;
    }

    static double applyFunc(const std::string& name, const std::vector<double>& a)
    {
        double x = a.empty() ? 0.0 : a[0];
        if (name == "sqrt")  return std::sqrt(x);
        if (name == "exp")   return std::exp(x);
        if (name == "log")   return std::log(x);
        if (name == "log10") return std::log10(x);
        if (name == "sin")   return std::sin(x);
        if (name == "cos")   return std::cos(x);
        if (name == "tan")   return std::tan(x);
        if (name == "asin")  return std::asin(x);
        if (name == "acos")  return std::acos(x);
        if (name == "atan")  return std::atan(x);
        if (name == "abs")   return std::fabs(x);
        if (name == "pow")   return std::pow(x, a.size() > 1 ? a[1] : 0.0);
        return 0.0;
    }
};

inline double evalCStr(const char* expr)
{
    if (!expr) return 0.0;
    ExprParser parser(expr);
    return parser.parse();
}

// Return the substring [0, pos-1] (everything before pos), or "" if pos <= 0.
inline td::String beforePos(const td::String& s, int pos)
{
    if (pos <= 0) return td::String();
    return s.subStr(0, pos - 1);
}

// Tokenize a whitespace-separated data row and evaluate each token.
void tokenizeAndEval(const char* p, std::vector<double>& out)
{
    while (*p)
    {
        while (*p == ' ' || *p == '\t') ++p;
        if (*p == 0) break;
        const char* s = p;
        while (*p && *p != ' ' && *p != '\t') ++p;
        std::string tok(s, static_cast<size_t>(p - s));
        out.push_back(evalCStr(tok.c_str()));
    }
}

// Read a "[ ... ];" matrix block from the stream (the header line that opened the
// block has already been consumed). Each data row is split on whitespace and each
// token evaluated. Stops at the line containing the closing ']'.
void readMatrixBlock(fo::InFile& f, std::vector<std::vector<double> >& rows)
{
    fo::LineNormal buffer;
    while (fo::getLine(f, buffer))
    {
        td::String line(buffer.c_str());

        int pc = line.find('%');           // strip MATLAB inline comment
        if (pc >= 0)
            line = beforePos(line, pc);

        bool closed = false;
        int rb = line.find(']');           // closing bracket ends the block
        if (rb >= 0)
        {
            line = beforePos(line, rb);
            closed = true;
        }

        line = line.replace(";", " ");     // drop row-terminating semicolons
        line = line.trim();

        if (line.length() > 0)
        {
            std::vector<double> row;
            tokenizeAndEval(line.c_str(), row);
            if (!row.empty())
                rows.push_back(row);
        }

        if (closed)
            return;
    }
    // EOF before ']': accept whatever was collected.
}

inline int toInt(double v) { return static_cast<int>(std::lround(v)); }

// True if `line` begins the MATPOWER section `key` (e.g. "mpc.bus"). The char
// after the key must be a non-identifier char so "mpc.bus" does NOT match
// "mpc.bus_name", and "mpc.gen" does NOT match "mpc.gencost".
bool matchesSection(const td::String& line, const char* key)
{
    if (!line.beginsWith(key))
        return false;
    size_t n = std::strlen(key);
    if (line.length() <= static_cast<td::UINT4>(n))
        return true; // line is exactly the key
    char c = line.c_str()[n];
    bool identChar = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                     (c >= '0' && c <= '9') || c == '_';
    return !identChar;
}

} // anonymous namespace

double evaluateExpr(const td::String& expr)
{
    return evalCStr(expr.c_str());
}

bool parseCase(const td::String& fileName, Case& mpc, td::String& errMsg)
{
    mu::ScopedCLocale scopedLocale; // '.' as decimal separator on every platform/locale

    fo::InFile inFile;
    if (!fo::openExistingBinaryFile(inFile, fileName))
    {
        errMsg = "ERROR! Cannot open input MATPOWER file!";
        return false;
    }

    std::vector<std::vector<double> > busRows, genRows, branchRows;
    bool haveBase = false;

    fo::LineNormal buffer;
    while (fo::getLine(inFile, buffer))
    {
        td::String line(buffer.c_str());
        line = line.trim();
        if (line.length() == 0)
            continue;
        if (line.beginsWith("%"))
            continue;

        if (matchesSection(line, "mpc.baseMVA"))
        {
            int eq = line.find('=');
            if (eq < 0)
                continue;
            td::String rhs = line.subStr(eq + 1, -1);
            int pc = rhs.find('%');
            if (pc >= 0)
                rhs = beforePos(rhs, pc);
            rhs = rhs.replace(";", " ");
            rhs = rhs.trim();
            mpc.baseMVA = evaluateExpr(rhs);
            haveBase = true;
        }
        else if (matchesSection(line, "mpc.bus"))     // not 'mpc.bus_name'
        {
            readMatrixBlock(inFile, busRows);
        }
        else if (matchesSection(line, "mpc.gen"))     // not 'mpc.gencost'
        {
            readMatrixBlock(inFile, genRows);
        }
        else if (matchesSection(line, "mpc.branch"))
        {
            readMatrixBlock(inFile, branchRows);
        }
        // version, gencost, bus_name, and any other sections are ignored.
    }

    // --- Build buses (no skipping; all buses are kept) ---
    for (size_t i = 0; i < busRows.size(); ++i)
    {
        const std::vector<double>& r = busRows[i];
        if (r.size() < 9)
        {
            errMsg = "ERROR! Malformed mpc.bus row (too few columns).";
            return false;
        }
        Bus b;
        b.id   = toInt(r[0]);
        b.type = toInt(r[1]);
        b.Pd   = r[2];
        b.Qd   = r[3];
        b.Gs   = r[4];
        b.Bs   = r[5];
        b.Vm   = r[7];
        b.Va   = r[8];
        mpc.buses.push_back(b);
    }

    // --- Build generators (skip out-of-service: status col 7 < 0.1) ---
    for (size_t i = 0; i < genRows.size(); ++i)
    {
        const std::vector<double>& r = genRows[i];
        if (r.size() < 8)
        {
            errMsg = "ERROR! Malformed mpc.gen row (too few columns).";
            return false;
        }
        if (r[7] < 0.1)
            continue; // out-of-service generator
        Gen g;
        g.busId = toInt(r[0]);
        g.Pg    = r[1];
        g.Qg    = r[2];
        g.Qmax  = r[3];
        g.Qmin  = r[4];
        g.Vg    = r[5];
        g.mBase = (r.size() > 6) ? r[6] : 100.0;
        g.Pmax  = (r.size() > 8) ? r[8] : 0.0;
        g.Pmin  = (r.size() > 9) ? r[9] : 0.0;
        mpc.gens.push_back(g);
    }

    // --- Build branches (skip out-of-service: status col 10 < 0.1) ---
    for (size_t i = 0; i < branchRows.size(); ++i)
    {
        const std::vector<double>& r = branchRows[i];
        if (r.size() < 11)
        {
            errMsg = "ERROR! Malformed mpc.branch row (too few columns).";
            return false;
        }
        if (r[10] < 0.1)
            continue; // out-of-service branch
        Branch br;
        br.fbus  = toInt(r[0]);
        br.tbus  = toInt(r[1]);
        br.r     = r[2];
        br.x     = r[3];
        br.b     = r[4];
        br.ratio = (r[8] == 0.0) ? 1.0 : r[8]; // tap 0 means nominal 1.0
        br.angle = r[9];                        // phase shift retained but deferred for v1
        mpc.branches.push_back(br);
    }

    // --- Derived maps ---
    for (size_t i = 0; i < mpc.buses.size(); ++i)
        mpc.busIndex[mpc.buses[i].id] = static_cast<int>(i);

    for (size_t i = 0; i < mpc.gens.size(); ++i)
        mpc.gensByBus[mpc.gens[i].busId].push_back(static_cast<int>(i));

    // --- A PV bus with no in-service generator becomes PQ ---
    for (size_t i = 0; i < mpc.buses.size(); ++i)
    {
        Bus& b = mpc.buses[i];
        if (b.type == PV)
        {
            std::map<int, std::vector<int> >::const_iterator it = mpc.gensByBus.find(b.id);
            if (it == mpc.gensByBus.end() || it->second.empty())
                b.type = PQ;
        }
    }

    // --- Slack count ---
    mpc.slackCount = 0;
    for (size_t i = 0; i < mpc.buses.size(); ++i)
        if (mpc.buses[i].type == SLACK)
            ++mpc.slackCount;

    // --- Validation ---
    if (!haveBase || mpc.baseMVA <= 0.0)
    {
        errMsg = "ERROR! Base power (mpc.baseMVA) not defined or non-positive.";
        return false;
    }
    if (mpc.buses.empty())
    {
        errMsg = "ERROR! No buses found in MATPOWER case.";
        return false;
    }
    if (mpc.slackCount == 0)
    {
        errMsg = "ERROR! No slack (type 3) bus in the system.";
        return false;
    }

    char buf[160];
    std::snprintf(buf, sizeof(buf),
                  "Parsed %lu buses, %lu generators, %lu branches (baseMVA=%g).",
                  static_cast<unsigned long>(mpc.buses.size()),
                  static_cast<unsigned long>(mpc.gens.size()),
                  static_cast<unsigned long>(mpc.branches.size()),
                  mpc.baseMVA);
    errMsg = buf;
    return true;
}

} // namespace mp
