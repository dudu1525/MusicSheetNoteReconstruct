// OpenCVApplication.cpp : Defines the entry point for the console application.
//

#include "stdafx.h"
#include "common.h"
#include <opencv2/core/utils/logger.hpp>
#include <fstream>
using namespace std;
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//for displaying the image dinamically
Mat_<Vec3b> g_fullImg;
double g_zoom = 1.0;
int g_offsetX = 0, g_offsetY = 0;
bool g_dragging = false;
int g_dragStartX, g_dragStartY;

void showZoomed() {
	int winW = 1200, winH = 700; // your window size
	int srcW = (int)(winW / g_zoom);
	int srcH = (int)(winH / g_zoom);

	// Clamp offsets
	g_offsetX = max(0, min(g_offsetX, g_fullImg.cols - srcW));
	g_offsetY = max(0, min(g_offsetY, g_fullImg.rows - srcH));

	Rect roi(g_offsetX, g_offsetY,
		min(srcW, g_fullImg.cols - g_offsetX),
		min(srcH, g_fullImg.rows - g_offsetY));

	Mat_<Vec3b> cropped = g_fullImg(roi);
	Mat_<Vec3b> display;
	resize(cropped, display, Size(winW, winH), 0, 0, INTER_LINEAR);
	imshow("img", display);
}

void onMouse(int event, int x, int y, int flags, void*) {
	if (event == EVENT_MOUSEWHEEL) {
		double zoomFactor = (flags > 0) ? 1.15 : (1.0 / 1.15);
		// Zoom centered on mouse position
		g_offsetX += (int)(x / g_zoom * (1 - 1.0 / zoomFactor));
		g_offsetY += (int)(y / g_zoom * (1 - 1.0 / zoomFactor));
		g_zoom = max(0.2, min(g_zoom * zoomFactor, 10.0));
		showZoomed();
	}
	else if (event == EVENT_LBUTTONDOWN) {
		g_dragging = true;
		g_dragStartX = x;
		g_dragStartY = y;
	}
	else if (event == EVENT_LBUTTONUP) {
		g_dragging = false;
	}
	else if (event == EVENT_MOUSEMOVE && g_dragging) {
		g_offsetX -= (int)((x - g_dragStartX) / g_zoom);
		g_offsetY -= (int)((y - g_dragStartY) / g_zoom);
		g_dragStartX = x;
		g_dragStartY = y;
		showZoomed();
	}
}


/// ////////////////////////////////////////////////////////////////////////////////////////////////////////////////


float ROWHEIGHT = 0.0;//height of the 5-line row
float STAFFSPACE=0.0;//dist between 2 cont lines
float AVERAGE_NOTE_WIDTH = 0.0;
int ERR = 3;
enum noteType {
	FULL, HALF, FORTH, EIGTH, GROUP, UNDEFINED, DISCARDED

};//discarded = will not be used, hidden
//undefined, yet not processed
//group -> eights combined
enum pitch {
	C, D, E, F, G, A, B, C2, D2, E2, F2, G2, UNDEF
};
typedef struct {
	int label;
	int width;
	int height;
	int minRow;
	int maxRow;
	int minCol;
	int maxCol;
	int blackPixels;
	int whitePixels;
	noteType type;
	pitch pitch;

}Structure;



vector<Structure*> components;//potential notes
vector<Structure*> orderedNotes;


vector<int> horizontalPositions; //middle position for each horizontal line in the sheet
vector<int>allLines;//all lines (all pixel lines) of the horizontal lines
Mat_<int> labelmatrix;//labeling for finding the notes
int nrObjects = 0;


///HELPER FUNCTIONS--------------------------------------------------------------------------------------------------------------------------#################################

vector<int> calchist(Mat_<uchar> img, int nr_bins)
{
	vector<int> hist(nr_bins);
	float scale = nr_bins / 256.0;
	for (int i = 0; i < img.rows; i++)
		for (int j = 0; j < img.cols; j++)
		{
			hist[img(i, j) * scale]++; //value multiplied by (number of bins/max size of values(256) =values from 0 to 256 (grayscale))
		}

	return hist;


}
int globalThreshold(Mat_<uchar>& img)
{
	vector<int> hist = calchist(img, 256);
	int minval = 0, maxval = 0;
	for (int i = 0; i < hist.size(); i++)
		if (hist[i] != 0)
		{
			minval = i;
			break;
		}
	for (int i = hist.size() - 1; i >= 0; i--)
		if (hist[i] != 0)
		{
			maxval = i;
			break;
		}
	float t = (maxval + minval) / 2.0;
	float tprev = t - 0.2;
	float error = 0.1;

	while (abs(t - tprev) > error)
	{
		float mean1 = 0, mean2 = 0;
		int n1 = 0, n2 = 0;
		for (int i = minval; i < t; i++)
		{
			n1 += hist[i];

		}
		for (int i = t; i <= maxval; i++)
		{
			n2 += hist[i];

		}

		for (int i = minval; i < t; i++)
		{
			mean1 += hist[i] * i;
		}
		mean1 /= n1;
		for (int i = t; i <= maxval; i++)
		{
			mean2 += hist[i] * i;
		}
		mean2 /= n2;

		tprev = t;
		t = (mean1 + mean2) / 2.0;



	}

	return t;

}

void findHorizontalLinesPositions(Mat_<uchar>& transformedImage)
{
	vector<int>horizontalThresholds(transformedImage.rows, 0);
	vector<int> filteredOnce;
	for (int i = 0; i < transformedImage.rows; i++)
		for (int j = 0; j < transformedImage.cols; j++)
			if (transformedImage(i, j) == 0)//if black
				horizontalThresholds[i]++;

	int thresholdValue = 0.65 * transformedImage.cols;

	for (int i = 0; i < transformedImage.rows; i++)
		if (horizontalThresholds[i] > thresholdValue)
			filteredOnce.push_back(i);
	allLines = filteredOnce;
	for (int i = 0; i < filteredOnce.size(); i++)
	{
		int j = i;//get middle of a line composed of multiple pixel rows
		while (j + 1 < filteredOnce.size() && filteredOnce[j] + 1 == filteredOnce[j + 1])
		{
			j++;
		}
		int n = j - i + 1;
		int val = n * (2 * filteredOnce[i] + n - 1) / 2; //arithemtical progression
		val /= n;//mean value upon more close pixel lines
		horizontalPositions.push_back(val);
		i = j;

	}
	printf("horiz postions size:%d\n", horizontalPositions.size());
	for (int i = 0; i < horizontalPositions.size(); i += 5)
	{
	
		ROWHEIGHT += horizontalPositions[i+4] - horizontalPositions[i];
	}

	for (int i = 0; i < horizontalPositions.size(); i++)
	{
		cout << horizontalPositions[i] << endl;
	}
	ROWHEIGHT /= (horizontalPositions.size() / 5.0);
	STAFFSPACE = ROWHEIGHT / 4.0;
	printf("Height of 5 staff lines: %f and distance between 2 staff lines:%f \n", ROWHEIGHT, STAFFSPACE);
}

void labelImage(Mat_<uchar>& img)
{
	Mat_<int> labeled(img.rows, img.cols);
	int label = 0;
	int height = img.rows;
	int width = img.cols;



	for (int i = 0; i < height; i++)
		for (int j = 0; j < width; j++)
			labeled(i,j) = 0;

	for (int i = 0; i < height; i++)
		for (int j = 0; j < width; j++)
		{
			if (img(i, j) == 0 && labeled(i,j) == 0)
			{
				label++;

				queue<pair<int, int>> q;
				labeled(i,j) = label;
				q.push({ i,j });
				while (!q.empty())
				{

					pair<int, int> p = q.front();
					q.pop();
						int v1[8] = { -1,-1,-1, 0,0,1,1,1 };
						int v2[8] = { -1,0,1,-1,1,-1,0,1 };
						for (int k = 0; k < 8; k++)
						{
							int row = p.first + v1[k];
							int col = p.second + v2[k];

							if (row >= 0 && col >= 0 && row < img.rows && col < img.cols)
							{
								if (img(row, col) == 0 && labeled(row,col) == 0)
								{
									labeled(row,col) = label;
									q.push({ row, col });
								}
							}
						}
					

				}
			}

		}



	nrObjects = label;//save nr of total objects found
	labelmatrix = labeled;//save label matrix of all objects
	printf("number of shapes:%d\n", label);

}

void highlightObjects(Mat_<uchar>& img, int label)
{
	int elems = 0;
	int mincol = 9999, maxcol = 0, minrow = 99999, maxrow = 0;
	for (int i = 0; i < img.rows; i++)
	{
		for (int j = 0; j < img.cols; j++)
		{
			if (labelmatrix(i, j) == label)
			{
				elems++;
				if (i < minrow)
					minrow = i;
				if (i > maxrow)
					maxrow = i;
				if (j < mincol)
					mincol = j;
				if (j > maxcol)
					maxcol = j;
			}

		}
	}

	int height = maxrow - minrow;
	int width = maxcol - mincol;
	float aspectRatio = (float)width / height;


	if (height > 5 * STAFFSPACE || height < 0.8* STAFFSPACE || aspectRatio < 0.5f || elems < 20)//A FIRST filter for getting mostly notes in the components
	{
		for (int i = 0; i < img.rows; i++)
		{
			for (int j = 0; j < img.cols; j++)
			{
				if (labelmatrix(i, j) == label)
				{
					labelmatrix(i, j) = 0;
					img(i, j) = 255;
				}

			}
		}

	}
	else
	{
		if (elems > 50 && (maxrow - minrow) <= ROWHEIGHT + 15)
		{
			Structure* str = new Structure();
			str->height = height;
			str->width = width;
			str->label = label;
			str->minCol = mincol;
			str->maxCol = maxcol;
			str->minRow = minrow;
			str->maxRow = maxrow;
			str->type = UNDEFINED;
			str->pitch = UNDEF;
			str->blackPixels = elems;
			str->whitePixels = width * height - elems;
			components.push_back(str);

		}




	}

}

Mat_<uchar> erosion(Mat_<uchar>src, Mat_<uchar> strel)
{
	Mat_<uchar> dst(src.size());
	dst.setTo(255);

	for (int i = 0; i < src.rows; i++)
	{
		for (int j = 0; j < src.cols; j++)
		{
			bool fits = true;
			//for each pixel in the original image, check if the boundary given by the 'brush' is all active, if not, set to 255
			for (int u = 0; u < strel.rows; u++)
			{
				for (int v = 0; v < strel.cols; v++)
				{
					if (strel(u, v) == 0) //active elem
					{
						int i2 = i + u - strel.rows / 2;
						int j2 = j + v - strel.cols / 2;


						if (i2 < 0 || i2 >= src.rows || j2 < 0 || j2 >= src.cols)
						{
							fits = false;
							continue;
						}

						if (src(i2, j2) != 0)
						{
							fits = false;
						}
					}
				}
			}

			if (fits)
				dst(i, j) = 0;
		}
	}

	return dst;

}
bool isNoteFull(Structure* s, Mat_<uchar>& img)
{	

	Mat_<uchar> cpy(s->height+1, s->width+1);
	for (int i = s->minRow; i <= s->maxRow; i++)
	{

		for (int j = s->minCol; j <= s->maxCol; j++)
		{
			cpy(i - s->minRow, j - s->minCol) = img(i, j);
		}

	}
	Mat_<uchar> strel(1, 7);
	Mat_<uchar> strel2(6, 1);
	strel.setTo(0);
	strel2.setTo(0);
	Mat_<uchar> rez1 = erosion(cpy, strel);
	Mat_<uchar> rez2 = erosion(rez1, strel2);

	int nr = 0;
	for (int i = 0; i < cpy.rows; i++)
		for (int j = 0; j < cpy.cols; j++)
			if (rez2(i, j) == 0)
				nr++;
	if (nr > 10)
		return true;
	return false;


}
void secondFilterOverStructures(Mat_<uchar>& img)
{	
	Mat_<uchar> rez = img.clone();

	int baseWidth = 0	;
	int nrNotes=0;
	for (auto& s : components)
	{
		//cout << "aspect:" << (float)s->width / s->height << "Da";
	//	cout << "black:" << s->blackPixels << " white:" << s->whitePixels <<" ratio:"<<(float)s->blackPixels/s->whitePixels <<endl;
		if (s->height >= 0.8 * STAFFSPACE && s->height <= 1.5 * STAFFSPACE)
		{
			s->type = FULL;
		}
		else if ((float)s->blackPixels / s->whitePixels >= 0.61)//discard SYMBOLS or anything
		{
			s->type = DISCARDED;

			for (int i = s->minRow; i <= s->maxRow; i++)
				for (int j = s->minCol; j <= s->maxCol; j++)
				{
					img(i, j) = 255;
				}

		}
		else if ((float)s->blackPixels / s->whitePixels > 0.3) //this captures Halves and QUARTERS, EXCEPT MAIN C QUARTER
		{
			
				baseWidth += s->width;
				nrNotes++;
			//cout << "black:" << s->blackPixels << " white:" << s->whitePixels << " ratio:" << (float)s->blackPixels / s->whitePixels << endl;
			if (isNoteFull(s, img))//quarter
			{
				s->type = FORTH;
			}
			else//half note 
			{
				s->type = HALF;
			}
		}
		else //grouped, halves, Cs, Eights
		{//compare based on a base width

		}

	}
	baseWidth /= nrNotes;
	AVERAGE_NOTE_WIDTH = baseWidth;
	//second pass for rest of notes
	for (auto& s : components)
	{
		if (s->type == UNDEFINED)//REST OF NOTES
		{

			if (s->width >= 2.5 * baseWidth)
				s->type = GROUP;
			else if (s->width >= 0.8 * baseWidth && s->width <= 1.2 * baseWidth)
				s->type = HALF;
			else if (s->width >= 1.3 * baseWidth && s->width <= 1.7 * baseWidth)//edge case -> C 
			{
				s->pitch = C;
				if (isNoteFull(s, img))
				s->type = FORTH;
				else
					s->type = HALF;
			}
			else if (s->width > 1.7 * baseWidth && s->width <= 2.5* baseWidth)
				s->type = EIGTH;
					
		}

	}


}


//////////////////////////////////////////////////////////////////////////////////////////finding pitch of the note
string pitchToString(pitch p) {
	switch (p) {
	case C:  return "C";
	case D:  return "D";
	case E:  return "E";
	case F:  return "F";
	case G:  return "G";
	case A:  return "A";
	case B:  return "B";
	case C2: return "C2";
	case D2: return "D2";
	case E2: return "E2";
	case F2: return "F2";
	case G2: return "G2";
	default: return "?";
	}
}

bool isNoteReversed(Structure* s, Mat_<uchar>& img)
{	
	int blackPixelsFound = 0;
	int midRow = s->minRow + (s->maxRow - s->minRow) / 2;

	for (int i = s->minRow; i <=midRow; i++)
	{
		for (int j = s->minCol; j <= s->maxCol; j++)
		{
			if (img(i, j) == 0)//if black
			{
				blackPixelsFound++;
			}
		}
	}
	if (blackPixelsFound >= s->blackPixels / 2) //up until 0,5 of the bounding box of the note, found more than 50% of the total black pixels
	{
		
		return true;//note is reversed;
	}

	return false;
}

void findPitch(Structure* s, Mat_<uchar>& img, int typeNote)
{
	//0 -> normal note, 1 -> reversed, 2->doesent matter
	if (typeNote == 0 || typeNote == 2)
	{
		int refferencePoint = s->maxRow; //take lowest part of the note as refference when comparing to the lines


		for (int i = 0; i < horizontalPositions.size() / 5; i++)//each i index represents one of the 5 staff lines
		{//0 - highest in that 5 lines set (lowest value), 4 ->lowest (height within the image) (highest value, x increases as you go down the image)

			if (refferencePoint > (horizontalPositions[i * 5 + 4] + STAFFSPACE +2* ERR) )//means note is in another set
				continue;
			if (s->pitch != UNDEF)
				break;

			int firstLine = horizontalPositions[i*5];//lowest value
			int secondLine = horizontalPositions[i * 5+1];
			int thirdLine = horizontalPositions[i * 5+2];
			int forthLine = horizontalPositions[i * 5+3];
			int fifthLine = horizontalPositions[i * 5+4];//highest value

			if (refferencePoint < firstLine + ERR)
			{
				s->pitch = G2;
			}
			else if (refferencePoint < firstLine + STAFFSPACE / 2 + ERR) {
				s->pitch = F2;
			}
			else if (refferencePoint < secondLine + ERR) {
				s->pitch = E2;
			}
			else if (refferencePoint < secondLine + STAFFSPACE / 2 + ERR) {
				s->pitch = D2;
			}
			else if (refferencePoint < thirdLine + ERR) {
				s->pitch = C2;
			}
			else if (refferencePoint < thirdLine + STAFFSPACE / 2 + ERR) {
				s->pitch = B;
			}
			else if (refferencePoint < forthLine + ERR) {
				s->pitch = A;
			}
			else if (refferencePoint < forthLine + STAFFSPACE / 2 + ERR) {
				s->pitch = G;
			}
			else if (refferencePoint < fifthLine + ERR) {
				s->pitch = F;
			}
			else if (refferencePoint < fifthLine + STAFFSPACE / 2 + ERR) {
				s->pitch = E;
			}
			else if (refferencePoint < fifthLine + STAFFSPACE + ERR) {
				s->pitch = D;

			}
			else//lowest point
				s->pitch = C;

		}



	}
	else
	{
		int refferencePoint = s->minRow;
		for (int i = 0; i < horizontalPositions.size() / 5; i++)//each i index represents one of the 5 staff lines
		{//0 - highest in that 5 lines set (lowest value), 4 ->lowest (height within the image) (highest value, x increases as you go down the image)

			if (refferencePoint > (horizontalPositions[i * 5 + 4] + STAFFSPACE + 2 * ERR))//means note is in another set
				continue;
			if (s->pitch != UNDEF)
				break;

			int firstLine = horizontalPositions[i * 5];//lowest value
			int secondLine = horizontalPositions[i * 5 + 1];
			int thirdLine = horizontalPositions[i * 5 + 2];
			int forthLine = horizontalPositions[i * 5 + 3];
			int fifthLine = horizontalPositions[i * 5 + 4];//highest value

			if (refferencePoint < firstLine - STAFFSPACE  + ERR)
			{
				s->pitch = G2;
			}
			else if (refferencePoint < firstLine - STAFFSPACE / 2 + ERR) {
				s->pitch = F2;
			}
			else if (refferencePoint < secondLine - STAFFSPACE  + ERR) {
				s->pitch = E2;
			}
			else if (refferencePoint < secondLine - STAFFSPACE / 2 + ERR) {
				s->pitch = D2;
			}
			else if (refferencePoint < thirdLine - STAFFSPACE + ERR) {
				s->pitch = C2;
			}
			else if (refferencePoint < thirdLine - STAFFSPACE / 2 + ERR) {
				s->pitch = B;
			}
			else if (refferencePoint < forthLine - STAFFSPACE  + ERR) {
				s->pitch = A;
			}
			else if (refferencePoint < forthLine - STAFFSPACE / 2 + ERR) {
				s->pitch = G;
			}
			else if (refferencePoint < fifthLine - STAFFSPACE  + ERR) {
				s->pitch = F;
			}
			else if (refferencePoint < fifthLine - STAFFSPACE / 2 + ERR) {
				s->pitch = E;
			}
			else if (refferencePoint < fifthLine - STAFFSPACE  + ERR) {
				s->pitch = D;

			}
			else//lowest point
				s->pitch = C;

		}

	}


}
/////////////////////////////////////////////////////////////////////////////////////////// find notes of grouped notes
vector<int> verticalproject(Mat_<uchar> img, Structure* s)
{
	vector<int> rez(s->maxCol-s->minCol+1);
	
	for (int i = s->minRow; i <= s->maxRow; i++)
	{
		for (int j = s->minCol; j <= s->maxCol; j++)
		{
			if (img(i,j)==0)
			rez[j-s->minCol]++;

		}
	}
	

	return rez;
}
void degroupAndFindPitch(Structure* s, Mat_<uchar>& img, vector<Structure*>& newNotes)
{
	//find components after erosion

	int labels = 0;
	int mini = s->minRow;
	int maxi = s->maxRow;
	int minj = s->minCol;
	int maxj = s->maxCol;
	int v1[8] = { -1,-1,-1, 0,0,1,1,1 };
	int v2[8] = { -1,0,1,-1,1,-1,0,1 };
	Mat_<int> labelss (maxi - mini+1, maxj - minj+1, 0);

	for (int i =mini;i<=maxi;i++)
		for (int j = minj; j <= maxj; j++)
		{
			if (img(i, j) == 0 && labelss(i-mini,j-minj)==0)
			{
				labels++;
				labelss(i-mini, j-minj) = labels;
				queue<pair<int, int>> q;
				
				q.push({ i,j });
				while (!q.empty())
				{

					pair<int, int> p = q.front();
					q.pop();
					int v1[8] = { -1,-1,-1, 0,0,1,1,1 };
					int v2[8] = { -1,0,1,-1,1,-1,0,1 };
					for (int k = 0; k < 8; k++)
					{
						int row = p.first + v1[k];
						int col = p.second + v2[k];

						if (row >= mini && col >= minj && row <=maxi && col <= maxj)
						{
							if (img(row, col) == 0 && labelss(row-mini, col-minj) == 0)
							{
								labelss(row-mini, col-minj) = labels;
								q.push({ row, col });
							}
						}
					}


				}
			}

		}
	cout << "LABELS FOUND: " << labels<<endl;
	for (int k = 1; k <= labels; k++)
	{
		int count = 0;
		int minifound=99999, minjfound=99999, maxjfound=0, maxifound=0;
		for (int i = mini; i <= maxi; i++)
			for (int j = minj; j <= maxj; j++)
				if (labelss(i - mini, j - minj) == k)
				{
					count++;
					if (i < minifound)
						minifound = i;
					if (i > maxifound)
						maxifound = i;
					if (j < minjfound)
						minjfound = j;
					if (j > maxjfound)
						maxjfound = j;
				}
		int width = maxjfound - minjfound;

		if (count < 10 || width < 0.4 * AVERAGE_NOTE_WIDTH || width > 1.6 * AVERAGE_NOTE_WIDTH)
			continue;
		
		Structure* str = new Structure();
		str->width = width;
		//str->label = label;
		str->minCol = minjfound;
		str->maxCol = maxjfound;
		str->minRow = minifound;
		str->maxRow = maxifound;
		str->type = EIGTH;
		str->pitch = UNDEF;
		str->blackPixels = count;
		str->whitePixels = 0;//mark as 0 now
		//components.push_back(str);
		newNotes.push_back(str);
	}

	//find new pitches
	for (auto ss : newNotes)
	{
		

		findPitch(ss, img, 0);//find its pitch
	}



}
///rearrange notes
bool customSort(Structure* a, Structure* b)
{
	return a->minCol < b->minCol;
}
void print_note(Structure* s)
{
	switch (s->pitch)
	{
	case 0:
		cout << "C ";
		break;
	case 1:
		cout << "D ";

		break;
	case 2:
		cout << "E ";

		break;
	case 3:
		cout << "F ";

		break;
	case 4:
		cout << "G ";

		break;
	case 5:
		cout << "A ";

		break;
	case 6:
		cout << "B ";

		break;
	case 7:
		cout << "C2 ";

		break;

	case 8:
		cout << "D2 ";

		break;
	case 9:
		cout << "E2 ";

		break;
	case 10:
		cout << "F2 ";

		break;
	case 11:
		cout << "G2 ";

		break;
	default:
		cout << " undefined ";
		break;
	}
	switch (s->type)
	{
	case 0:
		cout << "FULL" << endl;
		break;
	case 1:
		
		cout << "HALF" << endl;
		break;
	case 2:
		
		cout << "FORTH" << endl;
		break;
	case 3:
		
		cout << "EIGHT" << endl;
		break;
	case 4:
		cout << "GROUP" << endl;
		break;
	default: 
		cout << "UNDEFINED" << endl;
			break;


	}

}
void rearrangeNotes(int imgHeight)
{
	vector<int> thresholds;
	
		
	for (int i = 0; i < (horizontalPositions.size() / 5) -1; i++)//traverse between the lines
	{
		int newMid = (horizontalPositions[i * 5 + 4] + horizontalPositions[(i + 1) * 5])/2;
		thresholds.push_back(newMid);

		cout << newMid << " ";
	}
	thresholds.push_back(imgHeight);
	int prevThreshold = 0;
	for (int i = 0; i < thresholds.size(); i++)
	{
		vector<Structure*> temp;
		for (auto s : components)
		{	if (s->type!=UNDEFINED && s->type!=GROUP && s->type!=DISCARDED)
			if (s->maxRow >= prevThreshold && s->maxRow < thresholds[i])
			{
				temp.push_back(s);
			}

		}
		sort(temp.begin(), temp.end(), customSort);
		for (auto s : temp)
			orderedNotes.push_back(s);
		prevThreshold = thresholds[i];
	}



}
/////////////////////////////////////////////////////////////////////////////////////////////////////////////////export notes
void exportNotesCSV()
{
	ofstream out("notes.json");

	out << "[\n";

	for (int i = 0; i < orderedNotes.size(); i++)
	{
		Structure* s = orderedNotes[i];

		out << "  {\n";

		out << "    \"pitch\": " << s->pitch << ",\n";
		out << "    \"type\": " << s->type << ",\n";
		out << "    \"x\": " << (s->minCol+s->maxCol)/2 << ",\n";
		out << "    \"y\": " << s->maxRow+15 << "\n";//+15 so its right under the note

		out << "  }";

		if (i != orderedNotes.size() - 1)
			out << ",";

		out << "\n";
	}

	out << "]";


}
//MAIN FUNCTIONS CALLED ----------------------------------------------------------------------------------------------------------------------################################MAIN
int main(int argc, char** argv)
{
	cv::utils::logging::setLogLevel(cv::utils::logging::LOG_LEVEL_FATAL);
	if (argc < 2) {
		std::cerr << "Usage: app.exe <input_image> <output_json> [--show]" << std::endl;
		return 1;
	}
	string input_path = argv[1];//"images/LondonBridge.png"
	Mat_<uchar> img = imread(input_path);
	if (img.empty()) {
		std::cerr << " Could not read the image. Check the file path!" << std::endl;
		std::cin.get(); 
		return -1;
	}
	Mat_<uchar> transformed = img.clone(); //image binarized
	/////////////////////////////////////////////////////////threshold in order to then binarize the image

int t = globalThreshold(img);

	for (int i = 0; i < img.rows; i++)
		for (int j = 0; j < img.cols; j++)
			if (img(i, j) < t)
			{
				transformed(i, j) = 0;
			}
			else
				transformed(i, j) = 255;
	imshow("transformed", transformed);

	////////////////////////////////////////////////////////////horizontal projection
	findHorizontalLinesPositions(transformed);





	//////////////////////////////////////////clear lines and everything other than notes
	Mat_<uchar>afterLinesRemoved = transformed.clone();
	for (int i=0;i<img.rows;i++)
		for (int j = 0; j < img.cols; j++)
		{	
			auto it = find(allLines.begin(), allLines.end(), i);
			
			if (it != allLines.end() && afterLinesRemoved(i-1, j)!=0  )
			{
				afterLinesRemoved(i, j) = 255;
				
			}
		}

	imshow("after lines removed", afterLinesRemoved);

	////////////////////////////////////////////////////get labels for all objects of the image
		labelImage(afterLinesRemoved);

		////////////////////////////////////////////first filter on the objects
	for (int i =1;i<=nrObjects;i++)
	{
		highlightObjects(afterLinesRemoved, i);

	}



	Mat_<uchar>afterFirstFilter = afterLinesRemoved.clone();
	Mat_<uchar> resized1;//before second filter of the notes
	resize(afterFirstFilter, resized1, Size(), 0.3, 0.3);
	imshow("after first clear", resized1);
	///////////////////////////////////////////////////////filter notes and first criteria

	secondFilterOverStructures(afterLinesRemoved);

	



	for (auto& s : components)
	{
		if (s->type != GROUP && s->type != UNDEFINED && s->type != DISCARDED)
		{

			if (s->type == FULL)//notes without flag or stem, dont need to be checked for reversed or not
			{
				findPitch(s, afterLinesRemoved, 2);
			}
			else
			{
				bool isRev = isNoteReversed(s, afterLinesRemoved);
				findPitch(s, afterLinesRemoved, isRev);

			}
		}

	}

	//solve finding the notes in a grouped note and getting the pitch of each
	Mat_<uchar> beforeDegrouping = afterLinesRemoved.clone();
	Mat_<uchar> strel(1, 5);
	strel.setTo(0);
	Mat_<uchar> afterRemovingVerticalLines = erosion(beforeDegrouping, strel);

	//Mat_<uchar> resized;//before second filter of the notes
	////resize(afterRemovingVerticalLines, resized, Size(), 0.6, 0.6); // scale to 50%
	//imshow("img resizedd", resized);
	//waitKey();
	vector<Structure*> newNotes;
	for (auto& s : components)
	{
		if (s->type == GROUP)
		{
			degroupAndFindPitch(s, afterRemovingVerticalLines, newNotes);
		}
	}

	for (auto s : newNotes)
	{
		
		components.push_back(s);

	}



	//rearrange the notes into a .txt file in order they appear

	rearrangeNotes(img.rows);


	exportNotesCSV();










	Mat_<Vec3b> colorImg;
	//cvtColor(afterLinesRemoved, colorImg, COLOR_GRAY2BGR);
	cvtColor(img, colorImg, COLOR_GRAY2BGR);


	for (auto& s : components)
	{
		if (s->type == FORTH)
			rectangle(colorImg, Point(s->minCol, s->minRow), Point(s->maxCol, s->maxRow), Scalar(255, 0, 0), 2);
		else if (s->type == HALF)
			rectangle(colorImg, Point(s->minCol, s->minRow), Point(s->maxCol, s->maxRow), Scalar(0, 255, 0), 2);
		else if (s->type == FULL)
			rectangle(colorImg, Point(s->minCol, s->minRow), Point(s->maxCol, s->maxRow), Scalar(0, 255, 255), 2);
		else if (s->type == EIGTH)
			rectangle(colorImg, Point(s->minCol, s->minRow), Point(s->maxCol, s->maxRow), Scalar(0, 0, 255), 2);

		if (s->type != GROUP && s->type != UNDEFINED && s->type != DISCARDED && s->pitch != UNDEF)
		{
			string label = pitchToString(s->pitch);
			int textX = s->minCol;
			int textY = s->maxRow + 15; 
			putText(colorImg, label, Point(textX, textY),
				FONT_HERSHEY_SIMPLEX, 0.5, Scalar(0, 0, 255), 1);
		}
	}








	///////////////////////////////////////////////////////show the final image
	
	g_fullImg = colorImg; // full resolution image
	g_zoom = 0.5;         // initial zoom level
	g_offsetX = 0;
	g_offsetY = 0;

	namedWindow("img", WINDOW_AUTOSIZE);
	setMouseCallback("img", onMouse);
	showZoomed();
	waitKey(0);

	
	return 0;
}