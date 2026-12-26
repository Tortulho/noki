#include "nokiClass.hpp"

#include "runtimeobjectManager.hpp"
#include "environment.hpp"

#include <stdexcept>
#include <string_view>
#include <utility>

namespace
{
    void ownASTStringViews(
        ASTNode& node,
        std::deque<std::string>& storage
    )
    {
        if (std::holds_alternative<std::string_view>(node.as))
        {
            const std::string_view original =
                std::get<std::string_view>(node.as);

            storage.emplace_back(original);

            node.as = std::string_view(storage.back());
        }

        for (auto& child : node.children)
        {
            if (child != nullptr)
            {
                ownASTStringViews(*child, storage);
            }
        }
    }

    std::size_t countNestedClassDeclarations(
        const ASTNode& declaration
    )
    {
        std::size_t count = 0;

        for (const auto& member : declaration.children)
        {
            if (
                member == nullptr ||
                member->getType() !=
                    ASTNode::TypeNode::CLASS_DECLARATION
            )
            {
                continue;
            }

            ++count;
            count += countNestedClassDeclarations(*member);
        }

        return count;
    }

    // Uma classe derivada não pode redeclarar campos herdados,
    // nem declarar um campo com o nome de um método herdado.
    // Redefinir um método herdado (sobrescrita) é permitido.
    // O init não é herdado e as classes aninhadas também não.
    void validateInheritedMembers(
        const ASTNode& declaration,
        const NokiClass& base
    )
    {
        for (const auto& member : declaration.children)
        {
            if (
                member == nullptr ||
                member->children.empty() ||
                member->children[0] == nullptr ||
                member->children[0]->getType() !=
                    ASTNode::TypeNode::VARIABLE
            )
            {
                continue;
            }

            const ASTNode::TypeNode memberType =
                member->getType();

            if (
                memberType !=
                    ASTNode::TypeNode::CLASS_FIELD_DECLARATION &&
                memberType !=
                    ASTNode::TypeNode::FUNCTION_DECLARATION
            )
            {
                continue;
            }

            const std::string_view memberName =
                member->children[0]->getString();

            if (
                memberType ==
                    ASTNode::TypeNode::FUNCTION_DECLARATION &&
                memberName == "init"
            )
            {
                continue;
            }

            for (
                const NokiClass* ancestor = &base;
                ancestor != nullptr;
                ancestor = ancestor->getBaseDefinition()
            )
            {
                for (
                    const auto& inherited :
                    ancestor->getDeclaration().children
                )
                {
                    if (
                        inherited == nullptr ||
                        inherited->children.empty() ||
                        inherited->children[0] == nullptr ||
                        inherited->children[0]->getType() !=
                            ASTNode::TypeNode::VARIABLE
                    )
                    {
                        continue;
                    }

                    const ASTNode::TypeNode inheritedType =
                        inherited->getType();

                    if (
                        inheritedType !=
                            ASTNode::TypeNode::
                                CLASS_FIELD_DECLARATION &&
                        inheritedType !=
                            ASTNode::TypeNode::
                                FUNCTION_DECLARATION
                    )
                    {
                        continue;
                    }

                    if (
                        inherited->children[0]->getString() !=
                        memberName
                    )
                    {
                        continue;
                    }

                    if (
                        inheritedType ==
                        ASTNode::TypeNode::CLASS_FIELD_DECLARATION
                    )
                    {
                        throw std::runtime_error(
                            "Member '" +
                            std::string(memberName) +
                            "' redeclares a field inherited "
                            "from class '" +
                            ancestor->getClassName() + "'."
                        );
                    }

                    if (
                        inheritedType ==
                            ASTNode::TypeNode::
                                FUNCTION_DECLARATION &&
                        memberType ==
                            ASTNode::TypeNode::
                                CLASS_FIELD_DECLARATION
                    )
                    {
                        throw std::runtime_error(
                            "Field '" +
                            std::string(memberName) +
                            "' redeclares a method inherited "
                            "from class '" +
                            ancestor->getClassName() + "'."
                        );
                    }
                }
            }
        }
    }
}

NokiClass::NokiClass(
    RuntimeObjectManager* manager,
    RuntimeObjectTypeID objectTypeID,
    std::string moduleName,
    std::string className,
    std::string qualifiedName,
    RuntimeObjectTypeID classTypeID,
    Environment* moduleEnvironment,
    std::unique_ptr<ASTNode> declaration,
    RuntimeObjectInstanceID parentDefinitionID,
    RuntimeObjectInstanceID baseDefinitionID
)
    : RuntimeObject(manager, objectTypeID),
      moduleName(std::move(moduleName)),
      className(std::move(className)),
      qualifiedName(std::move(qualifiedName)),
      classTypeID(classTypeID),
      moduleEnvironment(moduleEnvironment),
      parentDefinitionID(parentDefinitionID),
      baseDefinitionID(baseDefinitionID),
      declaration(std::move(declaration))
{
    if (
        manager == nullptr ||
        moduleEnvironment == nullptr ||
        !manager->exists(classTypeID)
    )
    {
        throw std::runtime_error(
            "Invalid Noki class runtime registration."
        );
    }

    if (
        this->declaration == nullptr ||
        this->declaration->getType() !=
            ASTNode::TypeNode::CLASS_DECLARATION ||
        this->declaration->children.empty() ||
        this->declaration->children[0] == nullptr ||
        this->declaration->children[0]->getType() !=
            ASTNode::TypeNode::VARIABLE
    )
    {
        throw std::runtime_error(
            "Invalid Noki class declaration AST."
        );
    }

    if (
        this->declaration->children[0]->getString() !=
        this->className
    )
    {
        throw std::runtime_error(
            "Noki class name does not match its declaration."
        );
    }

    if (this->qualifiedName.empty())
    {
        throw std::runtime_error(
            "Noki class identity cannot be empty."
        );
    }

    if (
        parentDefinitionID != INVALID_CANONICAL_ID &&
        manager->findInstance(parentDefinitionID) == nullptr
    )
    {
        throw std::runtime_error(
            "Nested Noki class has no registered parent definition."
        );
    }

    // A base registada tem de corresponder à base declarada.
    bool declaresBase = false;

    if (
        std::holds_alternative<std::string_view>(
            this->declaration->as
        )
    )
    {
        declaresBase =
            !std::get<std::string_view>(
                this->declaration->as
            ).empty();
    }

    if (declaresBase != (baseDefinitionID != INVALID_CANONICAL_ID))
    {
        throw std::runtime_error(
            "Noki class base does not match its declaration."
        );
    }

    if (baseDefinitionID != INVALID_CANONICAL_ID)
    {
        const auto* base =
            dynamic_cast<const NokiClass*>(
                manager->findInstance(baseDefinitionID)
            );

        if (base == nullptr || !base->isCanonical())
        {
            throw std::runtime_error(
                "Noki class has no valid base definition."
            );
        }

        validateInheritedMembers(
            *this->declaration,
            *base
        );
    }

    // Fazer a definição independente do tempo de vida do
    // texto-fonte, incluindo os textos dos membros aninhados.
    ownASTStringViews(
        *this->declaration,
        ownedStrings
    );
}

NokiClass::NokiClass(
    RuntimeObjectManager* manager,
    RuntimeObjectTypeID objectTypeID,
    std::string moduleName,
    std::string className,
    std::string qualifiedName,
    RuntimeObjectTypeID classTypeID,
    Environment* moduleEnvironment,
    RuntimeObjectInstanceID canonicalDefinitionID,
    RuntimeObjectInstanceID parentDefinitionID,
    RuntimeObjectInstanceID baseDefinitionID
)
    : RuntimeObject(manager, objectTypeID),
      moduleName(std::move(moduleName)),
      className(std::move(className)),
      qualifiedName(std::move(qualifiedName)),
      classTypeID(classTypeID),
      moduleEnvironment(moduleEnvironment),
      canonicalDefinitionID(canonicalDefinitionID),
      parentDefinitionID(parentDefinitionID),
      baseDefinitionID(baseDefinitionID)
{
    if (
        manager == nullptr ||
        moduleEnvironment == nullptr ||
        !manager->exists(classTypeID) ||
        canonicalDefinitionID == INVALID_CANONICAL_ID
    )
    {
        throw std::runtime_error(
            "Invalid Noki class definition reference."
        );
    }

    if (baseDefinitionID != INVALID_CANONICAL_ID)
    {
        const auto* base =
            dynamic_cast<const NokiClass*>(
                manager->findInstance(baseDefinitionID)
            );

        if (base == nullptr || !base->isCanonical())
        {
            throw std::runtime_error(
                "Noki class has no valid base definition."
            );
        }
    }
}

RuntimeObjectInstanceID NokiClass::resolveBaseDefinitionID(
    const ASTNode& declaration,
    Environment& moduleEnvironment
)
{
    if (
        !std::holds_alternative<std::string_view>(
            declaration.as
        )
    )
    {
        return INVALID_CANONICAL_ID;
    }

    const std::string baseName(
        std::get<std::string_view>(declaration.as)
    );

    if (baseName.empty())
    {
        return INVALID_CANONICAL_ID;
    }

    RuntimeValue* value =
        moduleEnvironment.findLocalVar(baseName);

    if (value == nullptr)
    {
        throw std::runtime_error(
            "Base class '" + baseName + "' is not defined."
        );
    }

    if (!value->isObject())
    {
        throw std::runtime_error(
            "Base '" + baseName + "' is not a Noki class."
        );
    }

    const auto* baseClass =
        dynamic_cast<const NokiClass*>(value->getObject());

    if (
        baseClass == nullptr ||
        baseClass->getCanonicalDefinitionID() ==
            INVALID_CANONICAL_ID
    )
    {
        throw std::runtime_error(
            "Base '" + baseName + "' is not a Noki class."
        );
    }

    return baseClass->getCanonicalDefinitionID();
}

const NokiClass* NokiClass::getBaseDefinition() const
{
    if (baseDefinitionID == INVALID_CANONICAL_ID)
    {
        return nullptr;
    }

    RuntimeObjectManager* manager = getObjectManager();

    if (manager == nullptr)
    {
        throw std::runtime_error(
            "Noki class has no object manager."
        );
    }

    const auto* base =
        dynamic_cast<const NokiClass*>(
            manager->findInstance(baseDefinitionID)
        );

    if (base == nullptr || !base->isCanonical())
    {
        throw std::runtime_error(
            "Base Noki class definition is unavailable."
        );
    }

    return base;
}

bool NokiClass::isSameOrDerivedFrom(
    const NokiClass& ancestor
) const
{
    const RuntimeObjectInstanceID ancestorID =
        ancestor.getCanonicalDefinitionID();

    if (ancestorID == INVALID_CANONICAL_ID)
    {
        return false;
    }

    const NokiClass* candidate = this;

    while (candidate != nullptr)
    {
        if (candidate->getCanonicalDefinitionID() == ancestorID)
        {
            return true;
        }

        candidate = candidate->getBaseDefinition();
    }

    return false;
}

void NokiClass::establishCanonicalIdentity()
{
    RuntimeObjectManager* manager = getObjectManager();

    if (
        manager == nullptr ||
        declaration == nullptr ||
        getInstanceID() == INVALID_CANONICAL_ID ||
        manager->findInstance(getInstanceID()) != this ||
        canonicalDefinitionID != INVALID_CANONICAL_ID
    )
    {
        throw std::runtime_error(
            "Cannot establish canonical Noki class identity."
        );
    }

    canonicalDefinitionID = getInstanceID();
}

bool NokiClass::isCanonical() const noexcept
{
    return
        declaration != nullptr &&
        canonicalDefinitionID != INVALID_CANONICAL_ID &&
        canonicalDefinitionID == getInstanceID();
}

NokiClass* NokiClass::resolveCanonicalDefinition()
{
    if (isCanonical())
    {
        return this;
    }

    RuntimeObjectManager* manager = getObjectManager();

    if (
        manager == nullptr ||
        canonicalDefinitionID == INVALID_CANONICAL_ID
    )
    {
        throw std::runtime_error(
            "Noki class has no valid canonical definition."
        );
    }

    auto* canonical =
        dynamic_cast<NokiClass*>(
            manager->findInstance(canonicalDefinitionID)
        );

    if (
        canonical == nullptr ||
        !canonical->isCanonical()
    )
    {
        throw std::runtime_error(
            "Canonical Noki class definition is unavailable."
        );
    }

    return canonical;
}

const NokiClass* NokiClass::resolveCanonicalDefinition() const
{
    if (isCanonical())
    {
        return this;
    }

    RuntimeObjectManager* manager = getObjectManager();

    if (
        manager == nullptr ||
        canonicalDefinitionID == INVALID_CANONICAL_ID
    )
    {
        throw std::runtime_error(
            "Noki class has no valid canonical definition."
        );
    }

    const auto* canonical =
        dynamic_cast<const NokiClass*>(
            manager->findInstance(canonicalDefinitionID)
        );

    if (
        canonical == nullptr ||
        !canonical->isCanonical()
    )
    {
        throw std::runtime_error(
            "Canonical Noki class definition is unavailable."
        );
    }

    return canonical;
}

const ASTNode& NokiClass::getDeclaration() const
{
    const NokiClass* canonical =
        resolveCanonicalDefinition();

    if (canonical->declaration == nullptr)
    {
        throw std::runtime_error(
            "Canonical Noki class has no AST."
        );
    }

    return *canonical->declaration;
}

std::unique_ptr<RuntimeObject> NokiClass::clone() const
{
    RuntimeObjectManager* manager = getObjectManager();

    if (
        manager == nullptr ||
        canonicalDefinitionID == INVALID_CANONICAL_ID
    )
    {
        throw std::runtime_error(
            "Cannot clone an unregistered Noki class."
        );
    }

    // Verificar que a definição original continua acessível.
    (void)getDeclaration();

    // Criar uma cópia registada que aponta para a mesma
    // definição canónica, sem copiar a AST.
    return manager->createObject<NokiClass>(
        getTypeID(),
        moduleName,
        className,
        qualifiedName,
        classTypeID,
        moduleEnvironment,
        canonicalDefinitionID,
        parentDefinitionID,
        baseDefinitionID
    );
}

void NokiClass::addNestedClass(
    const std::string& name,
    RuntimeValue value
)
{
    if (!isCanonical())
    {
        throw std::runtime_error(
            "Nested classes can only be registered "
            "in a canonical Noki class."
        );
    }

    if (name.empty() || !value.isObject())
    {
        throw std::runtime_error(
            "Invalid nested Noki class value."
        );
    }

    auto* nestedClass =
        dynamic_cast<NokiClass*>(value.getObject());

    if (
        nestedClass == nullptr ||
        !nestedClass->isCanonical() ||
        nestedClass->getParentDefinitionID() !=
            getCanonicalDefinitionID() ||
        nestedClass->getClassName() != name ||
        nestedClass->getQualifiedName() !=
            qualifiedName + "::" + name
    )
    {
        throw std::runtime_error(
            "Nested Noki class has an invalid identity."
        );
    }

    const auto [it, inserted] =
        nestedClasses.emplace(name, std::move(value));

    if (!inserted)
    {
        throw std::runtime_error(
            "Duplicate nested Noki class: " + name
        );
    }
}

RuntimeValue* NokiClass::findNestedClass(
    const std::string& name
)
{
    NokiClass* canonical =
        resolveCanonicalDefinition();

    auto it = canonical->nestedClasses.find(name);

    if (it == canonical->nestedClasses.end())
    {
        return nullptr;
    }

    return &it->second;
}

const RuntimeValue* NokiClass::findNestedClass(
    const std::string& name
) const
{
    const NokiClass* canonical =
        resolveCanonicalDefinition();

    auto it = canonical->nestedClasses.find(name);

    if (it == canonical->nestedClasses.end())
    {
        return nullptr;
    }

    return &it->second;
}

void NokiClass::registerNestedClasses(
    RuntimeObjectManager& manager,
    RuntimeObjectTypeID metaTypeID,
    std::vector<RuntimeObjectTypeID>& registeredTypeIDs
)
{
    if (!isCanonical())
    {
        throw std::runtime_error(
            "Nested classes can only be registered "
            "from a canonical class definition."
        );
    }

    if (!manager.exists(metaTypeID))
    {
        throw std::runtime_error(
            "Noki class meta-type is not registered."
        );
    }

    const ASTNode& classDeclaration =
        getDeclaration();

    // Reservar memória para todos os IDs antes de começar
    // a registar os tipos dos descendentes.
    const std::size_t nestedCount =
        countNestedClassDeclarations(classDeclaration);

    if (
        nestedCount >
        registeredTypeIDs.max_size() -
            registeredTypeIDs.size()
    )
    {
        throw std::length_error(
            "Too many nested Noki class declarations."
        );
    }

    registeredTypeIDs.reserve(
        registeredTypeIDs.size() + nestedCount
    );

    for (const auto& member : classDeclaration.children)
    {
        if (
            member == nullptr ||
            member->getType() !=
                ASTNode::TypeNode::CLASS_DECLARATION
        )
        {
            continue;
        }

        if (
            member->children.empty() ||
            member->children[0] == nullptr ||
            member->children[0]->getType() !=
                ASTNode::TypeNode::VARIABLE
        )
        {
            throw std::runtime_error(
                "Invalid nested Noki class declaration."
            );
        }

        const std::string nestedName(
            member->children[0]->getString()
        );

        const std::string nestedQualifiedName =
            qualifiedName + "::" + nestedName;

        if (manager.exists(nestedQualifiedName))
        {
            throw std::runtime_error(
                "Noki nested class type is already registered: " +
                nestedQualifiedName
            );
        }

        auto nestedDeclaration =
            ASTNode::ast_clone(*member);

        if (nestedDeclaration == nullptr)
        {
            throw std::runtime_error(
                "Failed to clone nested Noki class declaration."
            );
        }

        // Resolver a base antes de registar o tipo, para que uma
        // base inexistente não deixe registos por desfazer.
        const RuntimeObjectInstanceID nestedBaseID =
            resolveBaseDefinitionID(
                *nestedDeclaration,
                *moduleEnvironment
            );

        const RuntimeObjectTypeID nestedTypeID =
            manager.registerType(nestedQualifiedName);

        // O vector já tem capacidade reservada.
        registeredTypeIDs.push_back(nestedTypeID);

        // O ambiente conserva apenas os IDs para rollback,
        // não definições de classes.
        moduleEnvironment->registerNokiClassTypeID(
            nestedTypeID
        );

        auto nestedObject =
            manager.createObject<NokiClass>(
                metaTypeID,
                moduleName,
                nestedName,
                nestedQualifiedName,
                nestedTypeID,
                moduleEnvironment,
                std::move(nestedDeclaration),
                getCanonicalDefinitionID(),
                nestedBaseID
            );

        nestedObject->establishCanonicalIdentity();

        NokiClass* nestedObjectPointer =
            nestedObject.get();

        // Transferir o ownership para o RuntimeValue guardado
        // na definição canónica da classe exterior.
        addNestedClass(
            nestedName,
            RuntimeValue::fromObject(
                std::move(nestedObject)
            )
        );

        // Registar recursivamente os descendentes.
        nestedObjectPointer->registerNestedClasses(
            manager,
            metaTypeID,
            registeredTypeIDs
        );
    }
}