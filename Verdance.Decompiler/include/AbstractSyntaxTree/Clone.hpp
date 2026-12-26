//
// Created by Dottik on 1/10/2026.
//

#pragma once
#include "AbstractSyntaxTree/ASTNode.hpp"
#include "AbstractSyntaxTree/Nodes/CommentNode.hpp"
#include "VerdanceAllocator.hpp"

#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

std::shared_ptr<Statement> CloneStatement(const std::shared_ptr<Statement> &statement);

// Optional per-thread accumulator for the AST lifter's duplication budget. Every cloned node
// increments it, so pathological shared-arm re-lifting can stop before it exhausts memory.
inline thread_local std::size_t *g_cloneNodeCount = nullptr;

inline void CountClonedNode() {
    if (g_cloneNodeCount)
        ++*g_cloneNodeCount;
}

// Closure bodies are filled after their parent is lifted. A clone made in between would copy an empty body, so
// it is recorded here and filled from its source once that source is.
struct PendingCloneRegistry {
    std::unordered_set<const BlockStatementNode *> unfilled;
    std::unordered_multimap<const BlockStatementNode *, std::shared_ptr<BlockStatementNode>> mirrors;
};
inline thread_local PendingCloneRegistry *g_pendingClones = nullptr;

// Deep copy; Identifier objects stay shared so a rename still reaches every reference.
inline std::shared_ptr<Expression> CloneExpression(const std::shared_ptr<Expression> &expression) {
    if (!expression)
        return nullptr;
    CountClonedNode();
    const auto cloneAll = [](std::vector<std::shared_ptr<Expression>> &expressions) {
        for (auto &item : expressions)
            item = CloneExpression(item);
    };
    if (const auto node = NodeCast<TableBinaryExpressionNode>(expression)) {
        auto copy = Verdance::MakeShared<TableBinaryExpressionNode>(*node);
        copy->left = CloneExpression(copy->left);
        copy->right = CloneExpression(copy->right);
        return copy;
    }
    if (const auto node = NodeCast<BinaryExpressionNode>(expression)) {
        auto copy = Verdance::MakeShared<BinaryExpressionNode>(*node);
        copy->left = CloneExpression(copy->left);
        copy->right = CloneExpression(copy->right);
        return copy;
    }
    if (const auto node = NodeCast<CompoundBinaryExpressionNode>(expression)) {
        auto copy = Verdance::MakeShared<CompoundBinaryExpressionNode>(*node);
        copy->left = CloneExpression(copy->left);
        copy->right = CloneExpression(copy->right);
        return copy;
    }
    if (const auto node = NodeCast<IfExpressionNode>(expression)) {
        auto copy = Verdance::MakeShared<IfExpressionNode>(*node);
        copy->condition = CloneExpression(copy->condition);
        copy->thenExpr = CloneExpression(copy->thenExpr);
        copy->elseExpr = CloneExpression(copy->elseExpr);
        return copy;
    }
    if (const auto node = NodeCast<UnaryExpressionNode>(expression)) {
        auto copy = Verdance::MakeShared<UnaryExpressionNode>(*node);
        copy->operand = CloneExpression(copy->operand);
        return copy;
    }
    if (const auto node = NodeCast<IndexExpressionNode>(expression)) {
        auto copy = Verdance::MakeShared<IndexExpressionNode>(*node);
        copy->left = CloneExpression(copy->left);
        copy->right = CloneExpression(copy->right);
        return copy;
    }
    if (const auto node = NodeCast<MemberExpressionNode>(expression)) {
        auto copy = Verdance::MakeShared<MemberExpressionNode>(*node);
        copy->table = CloneExpression(copy->table);
        copy->key = CloneExpression(copy->key);
        return copy;
    }
    if (const auto node = NodeCast<IdentifierExpressionNode>(expression))
        return Verdance::MakeShared<IdentifierExpressionNode>(*node);
    if (const auto node = AsLiteral<TableLiteralNode>(expression)) {
        auto copy = Verdance::MakeShared<TableLiteralNode>(*node);
        cloneAll(copy->expressions);
        return copy;
    }
    if (const auto node = NodeCast<FunctionDeclarationNode>(expression)) {
        auto copy = Verdance::MakeShared<FunctionDeclarationNode>(*node);
        for (auto &[index, argument] : copy->argumentsNames)
            if (argument) {
                argument = Verdance::MakeShared<FunctionArgumentExpression>(*argument);
                argument->argumentName = CloneExpression(argument->argumentName);
                if (argument->type)
                    argument->type = CloneExpression(*argument->type);
            }
        copy->lpFunctionBody = std::static_pointer_cast<BlockStatementNode>(CloneStatement(copy->lpFunctionBody));
        if (g_pendingClones && node->lpFunctionBody && g_pendingClones->unfilled.contains(node->lpFunctionBody.get())) {
            g_pendingClones->mirrors.emplace(node->lpFunctionBody.get(), copy->lpFunctionBody);
            g_pendingClones->unfilled.insert(copy->lpFunctionBody.get());
        }
        return copy;
    }
    if (const auto node = NodeCast<NameCallExpressionNode>(expression)) {
        auto copy = Verdance::MakeShared<NameCallExpressionNode>(*node);
        copy->calledOn = CloneExpression(copy->calledOn);
        copy->callWhat = CloneExpression(copy->callWhat);
        cloneAll(copy->arguments);
        cloneAll(copy->rets);
        cloneAll(copy->retTypes);
        return copy;
    }
    if (const auto node = NodeCast<CallExpressionNode>(expression)) {
        auto copy = Verdance::MakeShared<CallExpressionNode>(*node);
        copy->callee = CloneExpression(copy->callee);
        cloneAll(copy->arguments);
        cloneAll(copy->rets);
        cloneAll(copy->retTypes);
        return copy;
    }
    if (const auto node = NodeCast<CommentNode>(expression))
        return Verdance::MakeShared<CommentNode>(*node);
    if (const auto node = NodeCast<VarArgExpression>(expression))
        return Verdance::MakeShared<VarArgExpression>(*node);
    if (const auto node = AsLiteral<NilLiteralNode>(expression))
        return Verdance::MakeShared<NilLiteralNode>(*node);
    if (const auto node = AsLiteral<BooleanLiteralNode>(expression))
        return Verdance::MakeShared<BooleanLiteralNode>(*node);
    if (const auto node = AsLiteral<NumberLiteralNode>(expression))
        return Verdance::MakeShared<NumberLiteralNode>(*node);
    if (const auto node = AsLiteral<IntegerLiteralNode>(expression))
        return Verdance::MakeShared<IntegerLiteralNode>(*node);
    if (const auto node = AsLiteral<StringLiteralNode>(expression))
        return Verdance::MakeShared<StringLiteralNode>(*node);
    if (const auto node = AsLiteral<VectorNode>(expression))
        return Verdance::MakeShared<VectorNode>(*node);
    if (const auto node = NodeCast<NoExpressionNode>(expression))
        return Verdance::MakeShared<NoExpressionNode>(*node);
    return expression;
}

inline std::shared_ptr<Statement> CloneStatement(const std::shared_ptr<Statement> &statement) {
    if (!statement)
        return nullptr;
    CountClonedNode();
    if (const auto expression = NodeCast<Expression>(statement))
        return CloneExpression(expression);
    const auto cloneBlock = [](std::shared_ptr<BlockStatementNode> &block) { block = std::static_pointer_cast<BlockStatementNode>(CloneStatement(block)); };
    if (const auto node = NodeCast<BlockStatementNode>(statement)) {
        auto copy = Verdance::MakeShared<BlockStatementNode>(*node);
        for (auto &child : copy->body)
            child = CloneStatement(child);
        return copy;
    }
    if (const auto node = NodeCast<VariableDeclarationNode>(statement)) {
        auto copy = Verdance::MakeShared<VariableDeclarationNode>(*node);
        copy->identifier = CloneExpression(copy->identifier);
        copy->value = CloneExpression(copy->value);
        if (copy->type)
            copy->type = CloneExpression(*copy->type);
        for (auto &identifier : copy->extraIdentifiers)
            identifier = CloneExpression(identifier);
        for (auto &value : copy->extraValues)
            value = CloneExpression(value);
        for (auto &type : copy->extraTypes)
            if (type)
                type = CloneExpression(type);
        return copy;
    }
    if (const auto node = NodeCast<AssignmentStatementNode>(statement)) {
        auto copy = Verdance::MakeShared<AssignmentStatementNode>(*node);
        copy->left = CloneExpression(copy->left);
        copy->right = CloneExpression(copy->right);
        for (auto &target : copy->extraLeft)
            target = CloneExpression(target);
        for (auto &value : copy->extraRight)
            value = CloneExpression(value);
        return copy;
    }
    if (const auto node = NodeCast<ExpressionStatementNode>(statement)) {
        auto copy = Verdance::MakeShared<ExpressionStatementNode>(*node);
        copy->expression = CloneExpression(copy->expression);
        return copy;
    }
    if (const auto node = NodeCast<ReturnStatementNode>(statement)) {
        auto copy = Verdance::MakeShared<ReturnStatementNode>(*node);
        for (auto &value : copy->returnValues)
            value = CloneExpression(value);
        return copy;
    }
    if (const auto node = NodeCast<IfStatementNode>(statement)) {
        auto copy = Verdance::MakeShared<IfStatementNode>(*node);
        copy->condition = CloneExpression(copy->condition);
        cloneBlock(copy->thenBranch);
        cloneBlock(copy->elseBranch);
        return copy;
    }
    if (const auto node = NodeCast<WhileStatementNode>(statement)) {
        auto copy = Verdance::MakeShared<WhileStatementNode>(*node);
        copy->condition = CloneExpression(copy->condition);
        cloneBlock(copy->body);
        return copy;
    }
    if (const auto node = NodeCast<RepeatStatementNode>(statement)) {
        auto copy = Verdance::MakeShared<RepeatStatementNode>(*node);
        copy->condition = CloneExpression(copy->condition);
        cloneBlock(copy->body);
        return copy;
    }
    if (const auto node = NodeCast<ForNumericNode>(statement)) {
        auto copy = Verdance::MakeShared<ForNumericNode>(*node);
        copy->loopVariable = CloneExpression(copy->loopVariable);
        copy->startVariable = CloneExpression(copy->startVariable);
        copy->increaseBy = CloneExpression(copy->increaseBy);
        copy->maxIncreased = CloneExpression(copy->maxIncreased);
        cloneBlock(copy->lpLoopBody);
        return copy;
    }
    if (const auto node = NodeCast<ForGeneralNode>(statement)) {
        auto copy = Verdance::MakeShared<ForGeneralNode>(*node);
        for (auto &variable : copy->loopVariables)
            variable = CloneExpression(variable);
        copy->generator = CloneExpression(copy->generator);
        copy->state = CloneExpression(copy->state);
        copy->index = CloneExpression(copy->index);
        cloneBlock(copy->body);
        return copy;
    }
    if (const auto node = NodeCast<ClassDeclarationNode>(statement)) {
        auto copy = Verdance::MakeShared<ClassDeclarationNode>(*node);
        copy->superclass = CloneExpression(copy->superclass);
        for (auto &method : copy->methods)
            method = std::static_pointer_cast<FunctionDeclarationNode>(CloneExpression(method));
        return copy;
    }
    if (const auto node = NodeCast<BreakStatementNode>(statement))
        return Verdance::MakeShared<BreakStatementNode>(*node);
    if (const auto node = NodeCast<ContinueStatementNode>(statement))
        return Verdance::MakeShared<ContinueStatementNode>(*node);
    return statement;
}
