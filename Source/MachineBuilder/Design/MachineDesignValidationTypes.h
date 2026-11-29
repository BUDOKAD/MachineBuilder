
#pragma once

#include "CoreMinimal.h"
#include "MachineDesignValidationTypes.generated.h"

UENUM(BlueprintType)
enum class EMachineDesignValidationSeverity : uint8
{
    Info,
    Warning,
    Error
};

UENUM(BlueprintType)
enum class EMachineDesignValidationCode : uint8
{
    InvalidDesignIdentity,
    UnsupportedSchemaVersion,
    InvalidParentRevision,
    InvalidDisplayName,

    InvalidNodeID,
    DuplicateNodeID,
    InvalidDefinitionIdentity,
    MissingPartDefinition,
    InvalidPartDefinition,
    InvalidNodeTransform,

    InvalidConnectionID,
    DuplicateConnectionID,
    InvalidConnectionType,
    MissingConnectionNode,
    SelfConnection,
    InvalidSocketName,
    MissingAttachmentPoint,
    IncompatibleConnectionType,
    OccupiedAttachmentPoint,

    EmptyDesign
};

/**
 * A structured diagnostic associated with a design,
 * node, connection or attachment point.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachineDesignValidationIssue
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Validation")
    EMachineDesignValidationSeverity Severity =
        EMachineDesignValidationSeverity::Error;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Validation")
    EMachineDesignValidationCode Code =
        EMachineDesignValidationCode::InvalidDesignIdentity;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Validation")
    FText Message;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Validation")
    FGuid DesignNodeID;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Validation")
    FGuid DesignConnectionID;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Validation")
    FName SocketName = NAME_None;
};

/**
 * Result of validating a machine design.
 *
 * A report without errors does not necessarily
 * indicate a functional or production-ready machine.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachineDesignValidationReport
{
    GENERATED_BODY()

public:

    const TArray<FMachineDesignValidationIssue>&
    GetIssues() const
    {
        return Issues;
    }

    int32 GetIssueCount() const
    {
        return Issues.Num();
    }

    int32 GetSeverityCount(
        EMachineDesignValidationSeverity Severity
    ) const
    {
        int32 Count = 0;

        for (const FMachineDesignValidationIssue& Issue : Issues)
        {
            if (Issue.Severity == Severity)
            {
                ++Count;
            }
        }

        return Count;
    }

    int32 GetErrorCount() const
    {
        return GetSeverityCount(
            EMachineDesignValidationSeverity::Error
        );
    }

    int32 GetWarningCount() const
    {
        return GetSeverityCount(
            EMachineDesignValidationSeverity::Warning
        );
    }

    bool HasErrors() const
    {
        return GetErrorCount() > 0;
    }

    bool HasWarnings() const
    {
        return GetWarningCount() > 0;
    }

    bool HasIssue(
        EMachineDesignValidationCode Code
    ) const
    {
        return Issues.ContainsByPredicate(
            [Code](
                const FMachineDesignValidationIssue& Issue)
            {
                return Issue.Code == Code;
            }
        );
    }

    void AddIssue(
        EMachineDesignValidationSeverity Severity,
        EMachineDesignValidationCode Code,
        const FText& Message,
        const FGuid& DesignNodeID = FGuid(),
        const FGuid& DesignConnectionID = FGuid(),
        FName SocketName = NAME_None
    )
    {
        FMachineDesignValidationIssue Issue;

        Issue.Severity = Severity;
        Issue.Code = Code;
        Issue.Message = Message;
        Issue.DesignNodeID = DesignNodeID;
        Issue.DesignConnectionID = DesignConnectionID;
        Issue.SocketName = SocketName;

        Issues.Add(MoveTemp(Issue));
    }

    void Append(
        const FMachineDesignValidationReport& Other
    )
    {
        if (this == &Other)
        {
            return;
        }

        Issues.Append(Other.Issues);
    }

    void Reset()
    {
        Issues.Reset();
    }

private:

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Validation",
        meta = (AllowPrivateAccess = "true")
    )
    TArray<FMachineDesignValidationIssue> Issues;
};
