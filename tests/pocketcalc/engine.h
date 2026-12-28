// Signed nine-digit decimal integers. Intermediate products fit in 64 bits.
// Evaluate left-to-right. As in C, integer division truncates toward zero.
enum { Max = 999999999, DivideByZero = 1, TooLarge, AfterResult, Entering, AwaitDigit };
typedef struct {
    int value, left, op, stage, error;
} Machine;
static void enter(Machine *m, int value) {
    m->value = value;
    m->stage = Entering;
    m->error = 0;
}
static void push(Machine *m, int key) {
    if (key == 'C' || (m->error && key >= '0' && key <= '9')) {
        m->value = m->left = m->op = m->stage = m->error = 0;
        if (key == 'C')
            return;
    }
    if (m->error)
        return;
    if (key >= '0' && key <= '9') {
        int old = m->stage == Entering ? m->value : 0;
        if (old > Max / 10 || old < -(Max / 10)) {
            m->error = TooLarge;
            return;
        }
        enter(m, old * 10 + (old < 0 ? '0' - key : key - '0'));
        return;
    }
    if (key == 'B') {
        if (m->stage == Entering)
            m->value /= 10;
        return;
    }
    if (key == 'S') {
        if (m->stage != AwaitDigit)
            m->value = -m->value;
        return;
    }
    if (key != '+' && key != '-' && key != '*' && key != '/' && key != '=')
        return;
    if (m->op && m->stage != AwaitDigit) {
        long long a = m->left, b = m->value, answer;
        if (m->op == '+')
            answer = a + b;
        else if (m->op == '-')
            answer = a - b;
        else if (m->op == '*')
            answer = a * b;
        else {
            if (!b) {
                m->error = DivideByZero;
                return;
            }
            answer = a / b;
        }
        if (answer > Max || answer < -Max) {
            m->error = TooLarge;
            return;
        }
        m->value = (int)answer;
    }
    m->left = m->value;
    m->stage = key == '=' ? AfterResult : AwaitDigit;
    m->op = key == '=' ? 0 : key;
}
