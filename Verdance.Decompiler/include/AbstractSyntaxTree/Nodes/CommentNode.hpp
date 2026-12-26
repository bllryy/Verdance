//
// Created by Dottik on 1/12/2025.
//

#pragma once
#include "AbstractSyntaxTree/ASTNode.hpp"

class CommentNode final : public Expression {
  public:
    std::string comment;
    bool bNewLine = true;
    // Verdance info note (suppressed by OmitVerdanceComments). false by default so warnings always emit.
    bool bIsInformational = false;
    CommentNode(const std::string &commentContent, bool newline, bool informational = false)
        : comment(commentContent), bNewLine(newline), bIsInformational(informational) {
        this->nodeKind = ASTNodeKind::Comment;
    }
    void Accept(Visitor *visitor) override { visitor->Visit(this); }
};
