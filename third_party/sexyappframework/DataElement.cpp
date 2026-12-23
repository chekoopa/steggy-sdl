#include "DescParser.h"
#include <memory>

using namespace Sexy;

DataElement::DataElement() :
	mIsList(false)
{
}

DataElement::~DataElement()
{
}

SingleDataElement::SingleDataElement()
{
	mIsList = false;
}

SingleDataElement::SingleDataElement(const std::string theString) :
	mString(theString)
{
	mIsList = false;
}

SingleDataElement::~SingleDataElement()
{
}

DataElement* SingleDataElement::Duplicate()
{
	SingleDataElement* aSingleDataElement = new SingleDataElement(*this);
	return aSingleDataElement;
}

ListDataElement::ListDataElement()
{
	mIsList = true;
}

ListDataElement::~ListDataElement()
{
	for (std::size_t i = 0; i < mElementVector.size(); i++)
		delete mElementVector[i];
}

ListDataElement::ListDataElement(const ListDataElement& theListDataElement)
{
	mIsList = true;
	try
	{
		for (auto* anElement : theListDataElement.mElementVector)
		{
			auto aCopy = std::unique_ptr<DataElement>(anElement->Duplicate());
			mElementVector.push_back(aCopy.get());
			aCopy.release();
		}
	}
	catch (...)
	{
		for (auto* anElement : mElementVector)
			delete anElement;
		throw;
	}
}

ListDataElement& ListDataElement::operator=(const ListDataElement& theListDataElement)
{
	if (this == &theListDataElement)
		return *this;

	ListDataElement aCopy(theListDataElement);
	mElementVector.swap(aCopy.mElementVector);

	return *this;
}

DataElement* ListDataElement::Duplicate()
{
	ListDataElement* aListDataElement = new ListDataElement(*this);
	return aListDataElement;
}
