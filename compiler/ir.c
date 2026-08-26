#include "ir.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ir_inst_t *emit_inst(ir_program_t *prog, ir_opcode_t op, ir_operand_t dest, ir_operand_t src1, ir_operand_t src2) {
    ir_inst_t *inst = (ir_inst_t *)hst_pool_alloc_zeroed(prog->pool, sizeof(ir_inst_t), 8);
    if (!inst) return NULL;

    inst->op = op;
    inst->dest = dest;
    inst->src1 = src1;
    inst->src2 = src2;
    inst->next = NULL;

    if (!prog->head) {
        prog->head = inst;
        prog->tail = inst;
    } else {
        prog->tail->next = inst;
        prog->tail = inst;
    }
    return inst;
}

static ir_operand_t make_none(void) {
    ir_operand_t op;
    memset(&op, 0, sizeof(op));
    op.kind = OPERAND_NONE;
    return op;
}

static ir_operand_t make_temp(uint32_t id) {
    ir_operand_t op;
    memset(&op, 0, sizeof(op));
    op.kind = OPERAND_TEMP;
    op.data.temp_id = id;
    return op;
}

static ir_operand_t make_const(int64_t val) {
    ir_operand_t op;
    memset(&op, 0, sizeof(op));
    op.kind = OPERAND_CONST;
    op.data.const_val = val;
    return op;
}

static ir_operand_t make_label(uint32_t id) {
    ir_operand_t op;
    memset(&op, 0, sizeof(op));
    op.kind = OPERAND_LABEL;
    op.data.label_id = id;
    return op;
}

static ir_operand_t make_sym(hst_symid_t sym_id, hst_handle_t handle) {
    ir_operand_t op;
    memset(&op, 0, sizeof(op));
    op.kind = OPERAND_SYM;
    op.data.sym.sym_id = sym_id;
    op.data.sym.handle = handle;
    return op;
}

static ir_operand_t gen_expr(ir_program_t *prog, ast_node_t *expr, hst_table_t *table) {
    if (!expr) return make_none();

    switch (expr->kind) {
        case AST_LITERAL_EXPR:
            return make_const(expr->data.literal.int_val);
        case AST_IDENT_EXPR:
            return make_sym(expr->data.ident.sym_id, expr->data.ident.handle);
        case AST_ASSIGN_EXPR: {
            ir_operand_t lhs = gen_expr(prog, expr->data.assign.left, table);
            ir_operand_t rhs = gen_expr(prog, expr->data.assign.right, table);
            emit_inst(prog, IR_OP_ASSIGN, lhs, rhs, make_none());
            return lhs;
        }
        case AST_BINARY_EXPR: {
            ir_operand_t s1 = gen_expr(prog, expr->data.binary.left, table);
            ir_operand_t s2 = gen_expr(prog, expr->data.binary.right, table);
            ir_operand_t dest = make_temp(prog->next_temp++);
            ir_opcode_t op = IR_OP_ADD;

            switch (expr->data.binary.op) {
                case TOK_PLUS:    op = IR_OP_ADD; break;
                case TOK_MINUS:   op = IR_OP_SUB; break;
                case TOK_STAR:    op = IR_OP_MUL; break;
                case TOK_SLASH:   op = IR_OP_DIV; break;
                case TOK_EQ:      op = IR_OP_CMP_EQ; break;
                case TOK_NEQ:     op = IR_OP_CMP_NEQ; break;
                case TOK_LT:      op = IR_OP_CMP_LT; break;
                case TOK_LTE:     op = IR_OP_CMP_LTE; break;
                case TOK_GT:      op = IR_OP_CMP_GT; break;
                case TOK_GTE:     op = IR_OP_CMP_GTE; break;
                default:          op = IR_OP_ADD; break;
            }

            emit_inst(prog, op, dest, s1, s2);
            return dest;
        }
        case AST_UNARY_EXPR: {
            ir_operand_t s = gen_expr(prog, expr->data.unary.operand, table);
            ir_operand_t dest = make_temp(prog->next_temp++);
            if (expr->data.unary.op == TOK_MINUS) {
                emit_inst(prog, IR_OP_SUB, dest, make_const(0), s);
            } else if (expr->data.unary.op == TOK_STAR) {
                emit_inst(prog, IR_OP_LOAD, dest, s, make_none());
            } else {
                emit_inst(prog, IR_OP_ASSIGN, dest, s, make_none());
            }
            return dest;
        }
        case AST_CALL_EXPR: {
            for (ast_node_list_t *arg = expr->data.call.args; arg != NULL; arg = arg->next) {
                ir_operand_t a = gen_expr(prog, arg->node, table);
                emit_inst(prog, IR_OP_PARAM, make_none(), a, make_none());
            }
            ir_operand_t dest = make_temp(prog->next_temp++);
            ir_operand_t callee = make_sym(expr->data.call.callee_sym_id, HST_HANDLE_INVALID);
            emit_inst(prog, IR_OP_CALL, dest, callee, make_none());
            return dest;
        }
        default:
            return make_none();
    }
}

static void gen_stmt(ir_program_t *prog, ast_node_t *stmt, hst_table_t *table) {
    if (!stmt) return;

    switch (stmt->kind) {
        case AST_PROGRAM: {
            for (ast_node_list_t *item = stmt->data.program.declarations; item != NULL; item = item->next) {
                gen_stmt(prog, item->node, table);
            }
            break;
        }
        case AST_FUNC_DECL: {
            ir_operand_t func_lbl = make_sym(stmt->data.func_decl.sym_id, HST_HANDLE_INVALID);
            emit_inst(prog, IR_OP_LABEL, func_lbl, make_none(), make_none());
            if (stmt->data.func_decl.body) {
                gen_stmt(prog, stmt->data.func_decl.body, table);
            }
            break;
        }
        case AST_BLOCK: {
            for (ast_node_list_t *s = stmt->data.block.stmts; s != NULL; s = s->next) {
                gen_stmt(prog, s->node, table);
            }
            break;
        }
        case AST_VAR_DECL: {
            if (stmt->data.var_decl.init_expr) {
                ir_operand_t rhs = gen_expr(prog, stmt->data.var_decl.init_expr, table);
                ir_operand_t lhs = make_sym(stmt->data.var_decl.sym_id, HST_HANDLE_INVALID);
                emit_inst(prog, IR_OP_ASSIGN, lhs, rhs, make_none());
            }
            break;
        }
        case AST_IF: {
            uint32_t l_then = prog->next_label++;
            uint32_t l_else = prog->next_label++;
            uint32_t l_end = prog->next_label++;

            ir_operand_t cond = gen_expr(prog, stmt->data.if_stmt.cond, table);
            emit_inst(prog, IR_OP_JUMP_IF, make_label(l_then), cond, make_none());
            emit_inst(prog, IR_OP_JUMP, make_label(l_else), make_none(), make_none());

            emit_inst(prog, IR_OP_LABEL, make_label(l_then), make_none(), make_none());
            gen_stmt(prog, stmt->data.if_stmt.then_branch, table);
            emit_inst(prog, IR_OP_JUMP, make_label(l_end), make_none(), make_none());

            emit_inst(prog, IR_OP_LABEL, make_label(l_else), make_none(), make_none());
            if (stmt->data.if_stmt.else_branch) {
                gen_stmt(prog, stmt->data.if_stmt.else_branch, table);
            }
            emit_inst(prog, IR_OP_LABEL, make_label(l_end), make_none(), make_none());
            break;
        }
        case AST_WHILE: {
            uint32_t l_start = prog->next_label++;
            uint32_t l_body = prog->next_label++;
            uint32_t l_end = prog->next_label++;

            emit_inst(prog, IR_OP_LABEL, make_label(l_start), make_none(), make_none());
            ir_operand_t cond = gen_expr(prog, stmt->data.while_stmt.cond, table);
            emit_inst(prog, IR_OP_JUMP_IF, make_label(l_body), cond, make_none());
            emit_inst(prog, IR_OP_JUMP, make_label(l_end), make_none(), make_none());

            emit_inst(prog, IR_OP_LABEL, make_label(l_body), make_none(), make_none());
            gen_stmt(prog, stmt->data.while_stmt.body, table);
            emit_inst(prog, IR_OP_JUMP, make_label(l_start), make_none(), make_none());
            emit_inst(prog, IR_OP_LABEL, make_label(l_end), make_none(), make_none());
            break;
        }
        case AST_FOR: {
            if (stmt->data.for_stmt.init) {
                gen_stmt(prog, stmt->data.for_stmt.init, table);
            }
            uint32_t l_start = prog->next_label++;
            uint32_t l_body = prog->next_label++;
            uint32_t l_end = prog->next_label++;

            emit_inst(prog, IR_OP_LABEL, make_label(l_start), make_none(), make_none());
            if (stmt->data.for_stmt.cond) {
                ir_operand_t cond = gen_expr(prog, stmt->data.for_stmt.cond, table);
                emit_inst(prog, IR_OP_JUMP_IF, make_label(l_body), cond, make_none());
                emit_inst(prog, IR_OP_JUMP, make_label(l_end), make_none(), make_none());
            }

            emit_inst(prog, IR_OP_LABEL, make_label(l_body), make_none(), make_none());
            gen_stmt(prog, stmt->data.for_stmt.body, table);
            if (stmt->data.for_stmt.step) {
                gen_expr(prog, stmt->data.for_stmt.step, table);
            }
            emit_inst(prog, IR_OP_JUMP, make_label(l_start), make_none(), make_none());
            emit_inst(prog, IR_OP_LABEL, make_label(l_end), make_none(), make_none());
            break;
        }
        case AST_RETURN: {
            ir_operand_t val = gen_expr(prog, stmt->data.return_stmt.expr, table);
            emit_inst(prog, IR_OP_RETURN, val, make_none(), make_none());
            break;
        }
        case AST_EXPR_STMT: {
            gen_expr(prog, stmt->data.expr_stmt.expr, table);
            break;
        }
        default:
            break;
    }
}

ir_program_t *ir_generate(ast_node_t *ast, hst_table_t *table, hst_pool_t *pool) {
    if (!ast || !pool) return NULL;

    ir_program_t *prog = (ir_program_t *)hst_pool_alloc_zeroed(pool, sizeof(ir_program_t), 8);
    if (!prog) return NULL;

    prog->pool = pool;
    prog->next_temp = 0;
    prog->next_label = 0;
    prog->head = NULL;
    prog->tail = NULL;

    gen_stmt(prog, ast, table);
    return prog;
}

static void print_operand(const ir_operand_t *op, const hst_table_t *table, FILE *stream) {
    switch (op->kind) {
        case OPERAND_NONE:
            break;
        case OPERAND_SYM: {
            hst_string_view_t name = hst_get_string(table, op->data.sym.sym_id);
            fprintf(stream, "%.*s", (int)name.length, name.data ? name.data : "?");
            break;
        }
        case OPERAND_TEMP:
            fprintf(stream, "t%u", op->data.temp_id);
            break;
        case OPERAND_CONST:
            fprintf(stream, "%lld", (long long)op->data.const_val);
            break;
        case OPERAND_LABEL:
            fprintf(stream, "L%u", op->data.label_id);
            break;
    }
}

void ir_print(const ir_program_t *prog, const hst_table_t *table, FILE *stream) {
    if (!prog) return;
    if (!stream) stream = stdout;

    fprintf(stream, "=== Three-Address Intermediate Representation (TAC) ===\n");
    for (const ir_inst_t *inst = prog->head; inst != NULL; inst = inst->next) {
        switch (inst->op) {
            case IR_OP_LABEL:
                if (inst->dest.kind == OPERAND_SYM) {
                    print_operand(&inst->dest, table, stream);
                    fprintf(stream, ":\n");
                } else {
                    fprintf(stream, "L%u:\n", inst->dest.data.label_id);
                }
                break;
            case IR_OP_ASSIGN:
                fprintf(stream, "  ");
                print_operand(&inst->dest, table, stream);
                fprintf(stream, " = ");
                print_operand(&inst->src1, table, stream);
                fprintf(stream, "\n");
                break;
            case IR_OP_ADD:
            case IR_OP_SUB:
            case IR_OP_MUL:
            case IR_OP_DIV:
            case IR_OP_CMP_EQ:
            case IR_OP_CMP_NEQ:
            case IR_OP_CMP_LT:
            case IR_OP_CMP_LTE:
            case IR_OP_CMP_GT:
            case IR_OP_CMP_GTE: {
                const char *op_sym = "+";
                switch (inst->op) {
                    case IR_OP_ADD: op_sym = "+"; break;
                    case IR_OP_SUB: op_sym = "-"; break;
                    case IR_OP_MUL: op_sym = "*"; break;
                    case IR_OP_DIV: op_sym = "/"; break;
                    case IR_OP_CMP_EQ: op_sym = "=="; break;
                    case IR_OP_CMP_NEQ: op_sym = "!="; break;
                    case IR_OP_CMP_LT: op_sym = "<"; break;
                    case IR_OP_CMP_LTE: op_sym = "<="; break;
                    case IR_OP_CMP_GT: op_sym = ">"; break;
                    case IR_OP_CMP_GTE: op_sym = ">="; break;
                    default: break;
                }
                fprintf(stream, "  ");
                print_operand(&inst->dest, table, stream);
                fprintf(stream, " = ");
                print_operand(&inst->src1, table, stream);
                fprintf(stream, " %s ", op_sym);
                print_operand(&inst->src2, table, stream);
                fprintf(stream, "\n");
                break;
            }
            case IR_OP_JUMP:
                fprintf(stream, "  goto L%u\n", inst->dest.data.label_id);
                break;
            case IR_OP_JUMP_IF:
                fprintf(stream, "  if ");
                print_operand(&inst->src1, table, stream);
                fprintf(stream, " goto L%u\n", inst->dest.data.label_id);
                break;
            case IR_OP_PARAM:
                fprintf(stream, "  param ");
                print_operand(&inst->src1, table, stream);
                fprintf(stream, "\n");
                break;
            case IR_OP_CALL:
                fprintf(stream, "  ");
                print_operand(&inst->dest, table, stream);
                fprintf(stream, " = call ");
                print_operand(&inst->src1, table, stream);
                fprintf(stream, "\n");
                break;
            case IR_OP_RETURN:
                fprintf(stream, "  return ");
                print_operand(&inst->dest, table, stream);
                fprintf(stream, "\n");
                break;
            case IR_OP_LOAD:
                fprintf(stream, "  ");
                print_operand(&inst->dest, table, stream);
                fprintf(stream, " = *");
                print_operand(&inst->src1, table, stream);
                fprintf(stream, "\n");
                break;
            case IR_OP_STORE:
                fprintf(stream, "  *");
                print_operand(&inst->dest, table, stream);
                fprintf(stream, " = ");
                print_operand(&inst->src1, table, stream);
                fprintf(stream, "\n");
                break;
            default:
                break;
        }
    }
    fprintf(stream, "========================================================\n");
}
