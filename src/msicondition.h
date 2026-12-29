// Windows Installer conditions are separate from MSI SQL. No external
// environment or registry access. Only an explicit query can observe pending states.
typedef struct {
    MsiSql input;
    MsiSession *session;
    unsigned depth, error, query;
} MsiCondition;
typedef struct {
    MsiText text;
    int number, integer, missing;
} MsiOperand;
enum { ConditionNone = 2, ConditionError = 3, ConditionUnknown = 4 };
static int msi_signed(MsiText t, int *out) {
    int negative = t.n && t.s[0] == '-';
    if (negative) {
        t.s++;
        t.n--;
    }
    u32 n;
    if (!msi_decimal(t, &n) || n > 0x7fffffffu)
        return 0;
    *out = negative ? -(int)n : (int)n;
    return 1;
}
static int condition_keyword(MsiSql *q, const char *token) {
    MsiSql next = *q;
    if (!sql_keyword(&next, token) || sql_peek(&next) == '.')
        return 0;
    *q = next;
    return 1;
}
static MsiOperand msi_operand(MsiCondition *c) {
    MsiSql *q = &c->input;
    MsiOperand v = {0};
    if (sql_char(q, '"')) {
        v.text = sql_delimited(q, '"');
        if (!v.text.s)
            c->error = 1;
        return v;
    }
    unsigned start = q->pos;
    u16 ch = sql_peek(q);
    if (ch == '&' || ch == '!' || ch == '$' || ch == '?') {
        start = ++q->pos;
        while (msi_name_char(sql_peek(q), start == q->pos))
            q->pos++;
        MsiText name = {q->s + start, q->pos - start};
        int installed, action;
        // Unknown names are empty strings for MsiEvaluateCondition.
        // Never authorize internal sequencing with unresolved state.
        if (!name.n || name.n > MsiPropertyName ||
            (!c->query && c->session->cost_step != CostDone))
            c->error = 1;
        else if (!cost_state(c->session, name, ch == '&' || ch == '!', &installed, &action)) {
            // In an internal sequence a missing component is not itself
            // permission to run an action. A decisive sibling can still
            // determine the result. The public query returns an empty string.
            if (!c->query) {
                MsiData *db = msi_books + c->session->index;
                MsiTable *t = msi_table(db, ch == '&' || ch == '!' ?
                                            MSI_LITERAL("Feature") : MSI_LITERAL("Component"));
                if (!t || !t->data || t->rows > 64)
                    c->error = 1;
                v.missing = 1;
            }
        } else {
            v.integer = 1;
            v.number = ch == '&' || ch == '$' ? action : installed;
        }
    } else if (ch == '-' || (ch >= '0' && ch <= '9')) {
        if (ch == '-')
            q->pos++;
        while (sql_peek(q) >= '0' && sql_peek(q) <= '9')
            q->pos++;
        v.integer = 1;
        if (!msi_signed((MsiText){q->s + start, q->pos - start}, &v.number))
            c->error = 1;
    } else {
        while (msi_name_char(sql_peek(q), start == q->pos))
            q->pos++;
        MsiText key = {q->s + start, q->pos - start};
        if (!key.n || key.n > MsiPropertyName)
            c->error = 1;
        else
            v.text = msi_get(c->session, key);
    }
    return v;
}
static int msi_order(MsiText a, MsiText b, int fold) {
    unsigned n = a.n < b.n ? a.n : b.n;
    for (unsigned i = 0; i < n; i++) {
        unsigned x = a.s[i], y = b.s[i];
        if (fold) {
            x = cfb_upper(x);
            y = cfb_upper(y);
        }
        if (x != y)
            return x < y ? -1 : 1;
    }
    return (a.n > b.n) - (a.n < b.n);
}
static int msi_predicate(MsiCondition *c) {
    MsiOperand left = msi_operand(c);
    MsiSql *q = &c->input;
    int fold = sql_char(q, '~');
    u16 first = sql_peek(q);
    if (first != '=' && first != '<' && first != '>') {
        if (fold)
            c->error = 1;
        if (left.missing)
            return ConditionUnknown;
        return left.integer ? left.number != 0 : left.text.n != 0;
    }
    q->pos++;
    u16 second = sql_peek(q);
    if (first != '=' && (second == '=' || (first == '<' && second == '>')))
        q->pos++;
    else
        second = 0;
    MsiOperand right = msi_operand(c);
    if (left.missing || right.missing)
        return ConditionUnknown;
    int cmp;
    if (left.integer || right.integer) {
        int a = left.number, b = right.number;
        if ((!left.integer && !msi_signed(left.text, &a)) ||
            (!right.integer && !msi_signed(right.text, &b)))
            return second == '>';
        cmp = (a > b) - (a < b);
    } else
        cmp = msi_order(left.text, right.text, fold);
    if (first == '=')
        return !cmp;
    if (second == '>')
        return cmp != 0;
    if (first == '<')
        return second ? cmp <= 0 : cmp < 0;
    return second ? cmp >= 0 : cmp > 0;
}
static int msi_expression(MsiCondition *c, unsigned min) {
    if (c->error || c->depth >= 24) {
        c->error = 1;
        return 0;
    }
    c->depth++;
    MsiSql *q = &c->input;
    int result;
    if (sql_char(q, '(')) {
        result = msi_expression(c, 1);
        if (!sql_char(q, ')'))
            c->error = 1;
    } else if (condition_keyword(q, "NOT")) {
        result = msi_expression(c, 6);
        if (result != ConditionUnknown)
            result = !result;
    } else
        result = msi_predicate(c);
    static const char *const op[] = {"", "IMP", "EQV", "XOR", "OR", "AND"};
    while (!c->error) {
        unsigned k = 5;
        while (k >= min && !condition_keyword(q, op[k]))
            k--;
        if (k < min)
            break;
        int other = msi_expression(c, k + 1);
        // Parse both sides even if one determines the answer. Bad syntax,
        // an unavailable table or a pre-cost term is always an error.
        if (result == ConditionUnknown || other == ConditionUnknown) {
            if (k == 5 && (!result || !other))
                result = 0;
            else if ((k == 4 && (result == 1 || other == 1)) ||
                     (k == 1 && (!result || other == 1)))
                result = 1;
            else
                result = ConditionUnknown;
            continue;
        }
        switch (k) {
        case 5:
            result &= other;
            break;
        case 4:
            result |= other;
            break;
        case 3:
            result ^= other;
            break;
        case 2:
            result = result == other;
            break;
        case 1:
            result = !result || other;
            break;
        }
    }
    c->depth--;
    return result;
}
static unsigned msi_evaluate(MsiSession *s, MsiText condition, int query) {
    MsiCondition c = {.input = {condition.s, condition.n, 0}, .session = s, .query = query};
    sql_space(&c.input);
    if (c.input.pos == c.input.n)
        return ConditionNone;
    unsigned result = msi_expression(&c, 1);
    sql_space(&c.input);
    return c.error || c.input.pos != c.input.n || result == ConditionUnknown
               ? ConditionError : result;
}
static unsigned msi_condition(MsiSession *s, MsiText condition) {
    return msi_evaluate(s, condition, 0);
}
