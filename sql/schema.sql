-- InspectPro database schema for Microsoft SQL Server (2016 SP1 or later, LocalDB included).
-- Run with:  sqlcmd -S "(localdb)\MSSQLLocalDB" -d InspectPro -i sql\schema.sql
-- Safe to run again: tables are created once, procedures are CREATE OR ALTER.
SET NOCOUNT ON;
-- Needed for the index on the computed Passed column (sqlcmd defaults QUOTED_IDENTIFIER to OFF).
SET QUOTED_IDENTIFIER ON;
SET ANSI_NULLS ON;
GO

IF OBJECT_ID(N'dbo.DefectCode', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.DefectCode (
        Code        CHAR(3)      NOT NULL CONSTRAINT PK_DefectCode PRIMARY KEY,
        Description NVARCHAR(60) NOT NULL
    );
    INSERT INTO dbo.DefectCode (Code, Description) VALUES
        ('DIM', N'Dimension out of tolerance'),
        ('SCR', N'Scratch or surface damage'),
        ('BUR', N'Burr'),
        ('CRK', N'Crack'),
        ('MIS', N'Missing feature'),
        ('OTH', N'Other');
END;
GO

IF OBJECT_ID(N'dbo.Inspection', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Inspection (
        InspectionId INT IDENTITY(1, 1) NOT NULL CONSTRAINT PK_Inspection PRIMARY KEY,
        PartNumber   VARCHAR(20)   NOT NULL,
        LotNumber    VARCHAR(30)   NOT NULL,
        Inspector    NVARCHAR(50)  NOT NULL,
        Nominal      DECIMAL(10,3) NOT NULL CONSTRAINT CK_Inspection_Nominal   CHECK (Nominal > 0),
        Tolerance    DECIMAL(10,3) NOT NULL CONSTRAINT CK_Inspection_Tolerance CHECK (Tolerance > 0),
        Measured     DECIMAL(10,3) NOT NULL CONSTRAINT CK_Inspection_Measured  CHECK (Measured >= 0),
        DefectCode   CHAR(3)       NULL CONSTRAINT FK_Inspection_DefectCode REFERENCES dbo.DefectCode (Code),
        Remarks      NVARCHAR(200) NULL,
        InspectedAt  DATETIME2(0)  NOT NULL CONSTRAINT DF_Inspection_InspectedAt DEFAULT SYSDATETIME(),
        -- Same pass rule as Inspection::passed() in C++.
        Passed AS CAST(CASE WHEN ABS(Measured - Nominal) <= Tolerance THEN 1 ELSE 0 END AS BIT) PERSISTED
    );
    -- Serves the part filter and the newest-first list.
    CREATE INDEX IX_Inspection_PartNumber ON dbo.Inspection (PartNumber, InspectionId DESC)
        INCLUDE (Passed, DefectCode);
END;
GO

CREATE OR ALTER PROCEDURE dbo.usp_AddInspection
    @PartNumber VARCHAR(20), @LotNumber VARCHAR(30), @Inspector NVARCHAR(50),
    @Nominal DECIMAL(10,3), @Tolerance DECIMAL(10,3), @Measured DECIMAL(10,3),
    @DefectCode CHAR(3) = NULL, @Remarks NVARCHAR(200) = NULL
AS
BEGIN
    SET NOCOUNT ON;
    INSERT INTO dbo.Inspection (PartNumber, LotNumber, Inspector, Nominal, Tolerance, Measured, DefectCode, Remarks)
    VALUES (@PartNumber, @LotNumber, @Inspector, @Nominal, @Tolerance, @Measured, @DefectCode, @Remarks);
    SELECT CAST(SCOPE_IDENTITY() AS INT) AS InspectionId;
END;
GO

CREATE OR ALTER PROCEDURE dbo.usp_UpdateInspection
    @InspectionId INT,
    @PartNumber VARCHAR(20), @LotNumber VARCHAR(30), @Inspector NVARCHAR(50),
    @Nominal DECIMAL(10,3), @Tolerance DECIMAL(10,3), @Measured DECIMAL(10,3),
    @DefectCode CHAR(3) = NULL, @Remarks NVARCHAR(200) = NULL
AS
BEGIN
    SET NOCOUNT ON;
    UPDATE dbo.Inspection
       SET PartNumber = @PartNumber, LotNumber = @LotNumber, Inspector = @Inspector,
           Nominal = @Nominal, Tolerance = @Tolerance, Measured = @Measured,
           DefectCode = @DefectCode, Remarks = @Remarks
     WHERE InspectionId = @InspectionId;
    IF @@ROWCOUNT = 0
        THROW 50001, N'Inspection not found.', 1;
END;
GO

CREATE OR ALTER PROCEDURE dbo.usp_DeleteInspection
    @InspectionId INT
AS
BEGIN
    SET NOCOUNT ON;
    DELETE FROM dbo.Inspection WHERE InspectionId = @InspectionId;
    IF @@ROWCOUNT = 0
        THROW 50001, N'Inspection not found.', 1;
END;
GO

-- @Result: 0 = all, 1 = passed only, 2 = failed only. Newest first.
CREATE OR ALTER PROCEDURE dbo.usp_FindInspections
    @PartPrefix VARCHAR(20) = '', @Result TINYINT = 0
AS
BEGIN
    SET NOCOUNT ON;
    -- Treat LIKE wildcards typed by the user as plain text.
    DECLARE @Pattern VARCHAR(70) =
        REPLACE(REPLACE(REPLACE(ISNULL(@PartPrefix, ''), '[', '[[]'), '%', '[%]'), '_', '[_]') + '%';
    SELECT InspectionId, PartNumber, LotNumber, Inspector, Nominal, Tolerance, Measured,
           DefectCode, Remarks, CONVERT(VARCHAR(19), InspectedAt, 120) AS InspectedAt
      FROM dbo.Inspection
     WHERE PartNumber LIKE @Pattern
       AND (@Result = 0 OR (@Result = 1 AND Passed = 1) OR (@Result = 2 AND Passed = 0))
     ORDER BY InspectionId DESC;
END;
GO

CREATE OR ALTER PROCEDURE dbo.usp_PartSummary
AS
BEGIN
    SET NOCOUNT ON;
    SELECT PartNumber,
           COUNT(*) AS Total,
           SUM(CASE WHEN Passed = 0 THEN 1 ELSE 0 END) AS Failed
      FROM dbo.Inspection
     GROUP BY PartNumber
     ORDER BY PartNumber;
END;
GO

CREATE OR ALTER PROCEDURE dbo.usp_DefectPareto
AS
BEGIN
    SET NOCOUNT ON;
    SELECT DefectCode, COUNT(*) AS DefectCount
      FROM dbo.Inspection
     WHERE DefectCode IS NOT NULL
     GROUP BY DefectCode
     ORDER BY COUNT(*) DESC, DefectCode;
END;
GO
