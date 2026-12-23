#include "DescParser.h"
#include <SDL_rwops.h>
#include <SDL_error.h>
#include <memory>

using namespace Sexy;

DescParser::DescParser()
{
	mCmdSep = CMDSEP_SEMICOLON;
	mCurrentLineNum = 0;
}

DescParser::~DescParser()
{
}

bool DescParser::Error(const std::string& theError)
{
	mError = theError;
	return false;
}

std::string DescParser::Unquote(const std::string& theQuotedString)
{
	if ((theQuotedString[0] == '\'') || (theQuotedString[0] == '"'))
	{
		char aQuoteChar = theQuotedString[0];
		std::string aLiteralString;
		bool lastWasQuote = false;

		for (std::size_t i = 0; i < theQuotedString.length(); i++)
		{
			if (theQuotedString[i] == aQuoteChar)
			{
				if (lastWasQuote)
					aLiteralString += aQuoteChar;

				lastWasQuote = true;
			}
			else
			{
				aLiteralString += theQuotedString[i];
				lastWasQuote = false;
			}
		}

		return aLiteralString;
	}
	else
		return theQuotedString;
}

bool DescParser::ParseToList(const std::string& theString, ListDataElement* theList, bool expectListEnd, int* theStringPos)
{
	bool inSingleQuotes = false;
	bool inDoubleQuotes = false;
	bool escaped = false;

	SingleDataElement* aCurSingleDataElement = NULL;

	int aStringPos = 0;

	if (theStringPos == NULL)
		theStringPos = &aStringPos;

	while (*theStringPos < (int) theString.length())
	{
		bool addSingleChar = false;
		char aChar = theString[(*theStringPos)++];

		bool isSeperator = (aChar == ' ') || (aChar == '\t') || (aChar == '\n') || (aChar == ',');

		if (escaped)
		{
			addSingleChar = true;
			escaped = false;
		}
		else
		{
			if ((aChar == '\'') && (!inDoubleQuotes))
				inSingleQuotes = !inSingleQuotes;
			else if ((aChar == '"') && (!inSingleQuotes))
				inDoubleQuotes = !inDoubleQuotes;

			if (aChar == '\\')
			{
				escaped = true;
			}
			else if ((!inSingleQuotes) && (!inDoubleQuotes))
			{
				if (aChar == ')')
				{
					if (expectListEnd)
						return true;
					else
					{
						Error("Unexpected List End");
						return false;
					}
				}
				else if (aChar == '(')
				{
					if (aCurSingleDataElement != NULL)
					{
						Error("Unexpected List Start");
						return false;
					}
					else
					{
						auto aChildList = std::make_unique<ListDataElement>();

						if (!ParseToList(theString, aChildList.get(), true, theStringPos))
							return false;

						theList->mElementVector.push_back(aChildList.get());
						aChildList.release();
					}
				}
				else if (isSeperator)
				{
					if (aCurSingleDataElement != NULL)
						aCurSingleDataElement = NULL;
				}
				else
					addSingleChar = true;
			}
			else
				addSingleChar = true;
		}

		if (addSingleChar)
		{
			if (aCurSingleDataElement == NULL)
			{
				auto aNewElement = std::make_unique<SingleDataElement>();
				theList->mElementVector.push_back(aNewElement.get());
				aCurSingleDataElement = aNewElement.release();
			}

			aCurSingleDataElement->mString += aChar;
		}
	}

	if (inSingleQuotes)
	{
		Error("Unterminated Single Quotes");
		return false;
	}

	if (inDoubleQuotes)
	{
		Error("Unterminated Double Quotes");
		return false;
	}

	if (expectListEnd)
	{
		Error("Unterminated List");
		return false;
	}

	return true;
}

bool DescParser::ParseDescriptorLine(const std::string& theDescriptorLine)
{
	ListDataElement aParams;
	if (!ParseToList(theDescriptorLine, &aParams, false, NULL))
		return false;

	if (aParams.mElementVector.size() > 0)
	{
		if (aParams.mElementVector[0]->mIsList)
		{
			Error("Missing Command");
			return false;
		}

		if (!HandleCommand(aParams))
			return false;
	}

	return true;
}

bool DescParser::LoadDescriptor(const std::string& theFileName)
{
	std::unique_ptr<SDL_RWops, decltype(&SDL_RWclose)> aStream(
		SDL_RWFromFile(theFileName.c_str(), "rb"), SDL_RWclose);
	if (!aStream)
		return Error(std::string("Could not open descriptor: ") + SDL_GetError());
	return LoadDescriptor(aStream.get());
}

bool DescParser::LoadDescriptor(SDL_RWops* aStream)
{
	mCurrentLineNum = 0;
	mCurrentLine.clear();
	mError.clear();
	if (aStream == nullptr)
		return Error("Descriptor stream is null");

	int aLineCount = 0;
	bool hasErrors = false;
	bool atEnd = false;
	char aBuffChar = 0;

	while (!atEnd)
	{
		int aChar;
		bool skipLine = false;
		bool atLineStart = true;
		bool inSingleQuotes = false;
		bool inDoubleQuotes = false;
		bool escaped = false;
		bool isIndented = false;

		for (;;)
		{
			if (aBuffChar != 0)
			{
				aChar = aBuffChar;
				aBuffChar = 0;
			}
			else
			{
				unsigned char aByte = 0;
				SDL_ClearError();
				if (SDL_RWread(aStream, &aByte, 1, 1) != 1)
				{
					atEnd = true;
					if (*SDL_GetError() != '\0')
					{
						Error(std::string("Descriptor read failed: ") + SDL_GetError());
						hasErrors = true;
					}
					break;
				}
				aChar = aByte;
			}

			if (aChar != '\r')
			{
				if (aChar == '\n')
					aLineCount++;

				if (((aChar == ' ') || (aChar == '\t')) && atLineStart)
					isIndented = true;

				if ((!atLineStart) || ((aChar != ' ') && (aChar != '\t') && (aChar != '\n')))
				{
					if (atLineStart)
					{
						if ((mCmdSep & CMDSEP_NO_INDENT) && (!isIndented) && (!mCurrentLine.empty()))
						{
							aBuffChar = aChar;
							break;
						}

						if (aChar == '#')
							skipLine = true;

						atLineStart = false;
					}

					if (aChar == '\n')
					{
						isIndented = false;
						atLineStart = true;
					}

					if ((aChar == '\n') && skipLine)
					{
						skipLine = false;
					}
					else if (!skipLine)
					{
						if (aChar == '\\' && (inSingleQuotes || inDoubleQuotes) && !escaped)
							escaped = true;
						else
						{
							if ((aChar == '\'') && !inDoubleQuotes && !escaped)
								inSingleQuotes = !inSingleQuotes;

							if ((aChar == '"') && !inSingleQuotes && !escaped)
								inDoubleQuotes = !inDoubleQuotes;

							if ((aChar == ';') && (mCmdSep & CMDSEP_SEMICOLON) && !inSingleQuotes && !inDoubleQuotes)
								break;

							if (escaped)
							{
								mCurrentLine += '\\';
								escaped = false;
							}

							if (mCurrentLine.empty())
								mCurrentLineNum = aLineCount + 1;

							mCurrentLine += static_cast<char>(aChar);
						}
					}
				}
			}
		}

		if (hasErrors)
			break;
		if (!mCurrentLine.empty())
		{
			if (!ParseDescriptorLine(mCurrentLine))
			{
				hasErrors = true;
				break;
			}
			mCurrentLine.clear();
		}
	}

	mCurrentLine.clear();
	mCurrentLineNum = 0;
	return !hasErrors;
}

